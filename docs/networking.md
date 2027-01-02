# Networking

## What goes over which transport

The clients and the servers talk through the sockets of standalone [Asio](https://think-async.com/Asio/),
with [Protocol Buffers](https://protobuf.dev/) for the messages. A networking library for games such as
[ENet](https://github.com/lsalzman/enet) adds reliable, ordered channels on top of UDP. Here TCP does
that part, for the messages that have to arrive, and UDP carries the worlds alone.

| Traffic | Goes over | Why |
|---|---|---|
| Logins, inputs, chat, bags, quests, events, drops on the ground | TCP with TLS 1.3 | It has to arrive, and in order |
| The world around a player, 20 times a second | UDP, unencrypted ([TLS](accounts.md#tls)) | A newer world follows a lost one 50 ms later, while TCP would hold it back until the lost one is sent again |
| The same worlds, until UDP works or where a network blocks it | The TCP connection | It is open since the hello |
| All of these for the client in a browser | A WebSocket to the gateway ([Online, through the gateway](web.md#online-through-the-gateway)) | A page can't open TCP or UDP sockets |

The record of the [decision](decisions/0012-tcp-for-inputs-udp-for-worlds.md) has the alternatives, and
the next section the measurements behind it.

## Packet loss over TCP and UDP

The server sends the world over TCP, or over UDP once the client asks for it. The `netem` service in
`compose.yaml` runs `tools/bench/netem.sh` in the server's network namespace with the `NET_ADMIN`
capability, and uses Linux netem to delay the server's packets and drop a share of them. It takes a
delay in milliseconds, then a loss in percent.

```bash
docker compose up -d --build
docker compose run --rm netem 50 5
docker compose run --rm netem 0 0
```

The script turns off segmentation offload on the server interface, since the kernel otherwise hands
netem up to 64 KB at a time and netem drops all the packets later cut from it together. It also
raises the netem queue to 100,000 packets, because the default of 1,000 overflows on a busy server.

`tools/bench/loss.sh` starts 200 bots over the given transport, steps the loss from 0 to 10% with
50 ms of delay, and after a minute per step asks Prometheus for the p50 and p99 of the bots' world
age. Like `load.sh`, it needs `curl` and `jq`.

```bash
mkdir -p tools/bench/results
tools/bench/loss.sh tcp > tools/bench/results/tcp.json
tools/bench/loss.sh udp > tools/bench/results/udp.json
```

| Loss | TCP | UDP |
|---|---|---|
| 0% | world up to a tick old, plus the delay | the same |
| Rising | p99 climbs with each step, as worlds wait for lost packets to be resent | p99 within a tick or two of no loss |
| 10% | can't keep up with 200 clients | as above |

The client and the bots therefore take their worlds over UDP by default, which works as follows.

- The client logs in and says hello over TCP. Input, and all else that has to arrive, stays on TCP.
- The client then sends the token in a UDP datagram to port 7777, four times a second until worlds
  arrive that way. The server sends that player's worlds to the datagram's source address, which
  home routers let through because the client spoke first. Until then, or when UDP is blocked, the
  worlds keep coming over TCP.
- Players and monsters go out in parts of up to 1,200 bytes, which keeps a part in one packet and
  avoids IP fragmentation, where the loss of one fragment loses the lot. A lost part leaves the
  players and monsters in it where they were for a tick. `common/protocol/parts.h` splits the world and
  reassembles it. Parts end with the player's data (id, experience, seed, land, cooldowns and
  known skills) and leave room for it with the nine skills a hotbar holds.

### Reading the worlds

The client reads the UDP socket once a frame, and takes all the datagrams that wait there
(`TakeDatagrams`, `client/net/datagrams.h`), the oldest first, through a socket that doesn't block.

Taking one datagram a frame would fall behind. A server tick is 50 ms, and a client under 20 frames a
second, or one in a crowd whose world comes as several parts, would read slower than the server sends.
The datagrams would wait in the socket's buffer of 786,896 bytes, which holds several seconds of worlds,
and the client would draw a world that many seconds old. Measured on a busy computer, the round trip is
6,032 ms with one datagram a frame and 100 inputs waiting for an answer, and 101 ms with 3 when a frame
takes all that wait. The numbers are in the client's Stats for nerds window
([Stats for nerds](frame.md#stats-for-nerds)).

## What each player gets

Each tick, the server sends a player the players and monsters near them (interest management).
Sending the whole world grows with the square of the player count, while most of it would be hidden
in the fog.

With $n$ players who get $k$ units each, $b$ bytes per unit and $f$ = 20 ticks a second, the server sends $B$ bytes a
second.

$$
B = f\, b\, n\, k
$$

The whole world with $m$ monsters has $k = n + m$, which gives the square. Interest management lowers $k$ to the units
near a player, and [the budget](#a-budget-for-each-client) limits $f b k$ to 48 KB a second, past which $B$ grows with $n$
alone.

- `Cells` (`server/world/cells.h`) sorts players and monsters into 32 m cells per tick, and the NPCs as they
  spawn and when one walks into another cell. `Views` (`server/net/interest.h`) puts together what the players of a
  cell are sent. A player gets their cell and two cells out in each direction
  (`kInterestCells`), which covers everyone within 64 m and some further out. Units therefore come
  into view beyond the 50 m nameplate range, partly in the fog. A monster in a cell that no player
  receives thinks once a second instead of per tick (`Watched`), and a monster looks for players in
  the same cell and the eight around it (`Around`, see
  [Monsters](monsters.md#kinds)).
- The cells are held in a flat grid (`CellGrid`), a vector over the rectangle of cells in use that
  grows to take in a new cell, which goes through the cells in order of x and then z, as a
  `std::map` of cells did. The server and the world keep their grids of players, monsters, watched
  cells and views from one tick to the next and fill them again, which reuses the memory of the
  lists of ids in them and seldom allocates.
- Finding what is near a unit through a grid is the
  [Spatial Partition](https://gameprogrammingpatterns.com/spatial-partition.html) pattern of Game
  Programming Patterns. The chapter moves a unit from cell to cell as it walks, while ours sorts the
  players and monsters again each tick. A loop over a grid goes through `CellGrid::Iterator`, which
  skips the empty cells and keeps the vectors of the grid private, as the
  [Iterator](https://www.geeksforgeeks.org/system-design/iterator-pattern/) pattern does. The
  [geometric search](https://algs4.cs.princeton.edu/92search/) section of Sedgewick and Wayne's
  *Algorithms* goes from such grids to kD trees.
- A world keeps the players and monsters in an `IdMap` (`server/world/id_map.h`), a vector of the
  units in the order of their ids beside a vector of the ids alone, which a
  [binary search](https://algs4.cs.princeton.edu/31elementary/) goes through to find one. The loops
  of a tick walk the units packed together and in the order of their ids, which keeps ties and tests
  deterministic. A unit that comes or goes moves the others in
  memory, which means code that holds a reference to one looks it up again once a unit has been added
  or taken away, as `World::CallAdds` copies the boss before the adds come in. Keeping data side by
  side in the order that a loop goes through it is the
  [Data Locality](https://gameprogrammingpatterns.com/data-locality.html) pattern of Game Programming
  Patterns.
- Players and monsters are serialized once a tick into pieces, and a world is a sequence of pieces,
  which protobuf reads as one message (`common/protocol/parts.h`). Over UDP the pieces are packed
  into parts. Players in one cell receive the same units, while a client's world leaves out what it
  already has (see [Only what's changed](#only-whats-changed)).
- A unit is serialized in three parts, which go to a client apart, as it lacks them. The place is where
  it stands, the way it faces and whether it stands, walks or runs. The name goes with the level,
  maximum health, weapon, guild, faction and looks (see [A character's looks](#a-characters-looks)), or
  with the kind of a monster. The rest is the health, the skill and what else changes in a fight. The
  client keeps the parts it isn't sent.
- A unit goes with a place in whole centimetres from the middle of the client's cell, which takes
  two bytes each way for all units the client gets (see [Places in whole
  millimetres](#places-in-whole-millimetres)).

`tools/bench/load.sh 100 12` on an Apple M4 Pro, with bots spread over the island and running on the
same machine as the server, gives these numbers.

| Each player gets | 20 ticks a second up to | At 1,200 players | Sent to each player, with 500 |
|---|---|---|---|
| The whole world | 800 players | 10.4 ticks a second | 377 KB/s |
| Within 96 m | 1,000 players | 15.5 ticks a second | 228 KB/s |
| Within 64 m | 1,200 players | 20, ticks of 36 ms (p50) | 135 KB/s |
| Within 64 m, names and levels once a second | 1,200 players | 20, ticks of 26 ms (p50) | 94 KB/s |

The bytes per player are $f b k$, and the first three rows send units in the same way. Their 377, 228 and 135 KB/s
therefore mean that a player got about 60% of the units within 96 m and 36% within 64 m.

On a VPS with 2 vCPUs and the bots on it too, the game server keeps 20 ticks a second up to about 700
players.

## Places in whole millimetres

The server keeps where a unit stands as whole millimetres east and south of the middle of the land, in a
`Coordinate` of 32 bits (`common/terrain/coordinate.h`), which reaches 2,147 km either way. A float
holds a place to the millimetre out to 16 km and loses it beyond that, while whole millimetres stay
exact however far out a land goes. The difference between two places comes from the millimetres
exactly, as metres in a float, for the game's distances and directions.

- `server/world/walking.h` moves a unit to the nearest millimetre, as the client's prediction does
  with the same code. Two machines then disagree about a step in the rare case where their results
  fall either side of a half millimetre, which keeps the client and the server in step even where one
  platform's `std::hypot` or `std::sin` differs from another's in the last bit. The whole build turns
  off fused multiply-add (`-ffp-contract=off` in the top `CMakeLists.txt`), which the terrain and
  walking alone had before.
- A diagonal goes up to half a millimetre a tick further along both axes than the speed gives, as a
  tick's step goes to the nearest millimetre each way, 2.21 m in a second at the walking speed of 2.2
  m/s.
- Players are saved in millimetres, as `x_mm` and `z_mm` ([Saving](saving.md)).

A unit's place goes in whole centimetres, as the `sint32` fields `x_cm` and `z_cm`, from the world's
`origin`, 36, which the server sets to the middle of the 32 m cell the client's player stands in and
sends in the client's part of all datagrams. The units a client gets are within two and a half
cells of that middle, 80 m, where a zigzag varint takes two bytes, which with the field's tag makes a
coordinate three bytes where a float took five. A coordinate of zero takes none.

- A unit's piece is serialized once a tick without the place (`Unplaced` in
  `common/protocol/parts.h`). The place goes in front of the rest for a client as their world is put
  together (`AppendTo`), from that client's origin, since protobuf reads a message's fields in
  whatever order they come. The budget counts a piece at the size from the origin (`SizeOf`).
- The hash `Remembered` checks a piece against covers the place to the centimetre beside the rest. The
  client keeps units from the land's middle, which keeps a unit that hasn't moved the same for the
  client when the next world comes from another origin, as the player crosses into another cell.
- `Parts` adds a part's origin to the units in it and keeps them from the land's middle, with `drawn_x` and
  `drawn_z` set to where they are, in metres. Interpolation and prediction move those floats, which
  the renderer, the bots and the tools go by while the server leaves them out.
- A unit in a [castle](castles.md#storeys) has a `storey` beside `x_cm` and `z_cm`, a `sint32` that is
  left out on the ground and takes two or three bytes on a floor. It's in `Position`, 3, `Player`, 24,
  `Monster`, 19, `Npc`, 12, and `GroundItem`, 7. A unit whose place alone goes has it in the gait, over
  the 256 steps of the yaw, which adds a byte from storey 1 up and which an older client reads as whole
  turns.
- A place a client names, as `walk_to`, `teleport` or a fishing `cast`, is a `Position` in whole
  centimetres from the land's middle, as are a line's place in the water and a duel's flag. The wind
  stays a `Point` of two floats, as it is a speed.

## What happens near you

A new world replaces the last, which gives the client the current state but drops what happened in
between, such as who hit whom and for how much, or a potion drunk as a skeleton struck. Those go as
events, delivered once each, which the client floats over their unit as combat text.

- The world records hits a player lands, damage to a player, health given back by a potion or a skill,
  and new levels as events (`Event` in `server/world/units.h`), with the player id, the monster id for a
  hit, the id of the player who struck another (`striker`), the amount, and whether it was critical or
  missed (`result`). Analytics uses the same events, keeping the kinds it counts (`ForAnalytics`) and
  dropping the blows, which come a second or so apart per player in a fight.
- A hit on a monster also has the accuracy and the chance of a critical hit of the player, the dodge of the monster and the
  damage before the roll (`Event.roll`), about ten bytes. They go to the player who struck, and `Updates::SendEvents` takes
  them out for the others.
- After the world, the server sends a player the events in their copy of the land from cells near
  theirs (`Near` in `server/world/cells.h`), the cells they receive units from, in one message a tick
  over TCP, which keeps them from being lost (`Event` in the protocol). Sending events after the
  world gives a TCP client the units first. Over UDP an event can arrive before the world of that tick, and the
  client draws the number once the unit has arrived.
- A death (`EVENT_DEATH`) goes to the player who died and to nobody else. It carries a sentence with what
  killed them, which the client translates as it does the server's other sentences.
- `client/ui/combat_text.h` draws your hits beside the monster or the player you struck, other damage
  over the player in red, health given back in green and a new level in gold. Hits by other players on a
  monster are small and white. An event kind from a newer server is ignored.
- The numbers over you have three places side by side, 104 points apart. A number takes the middle one, or one beside it
  while the last number there has risen for less than 0.8 s (`CombatText::FreePlace`). The blows of one monster stay in
  the middle, and those of three can be read at the same time.
- The numbers are upright digits in one flat color with an ink outline and a soft shadow. The number of your hit
  lands beside the target at 1.5 times the usual size, settles within 0.13 s, rises by 62 points and is gone at
  1.1 s (`PoseOf`). Hits take turns at three places. A hit that takes the place of an earlier one on the same
  target has the earlier one leave within 0.1 s, which keeps a flurry readable.
- A hit is compared with the running average of your hits (`Popup::heavy`). Between 1.15 and 2.15 times that
  average the number grows from 50 to 80 points.
- A [critical hit](combat.md) of yours is orange at 92 points. It lands at 1.8 times the usual size, falls to 0.9 and is back
  at 1 after 0.22 s (`CombatText::kPops`), and rises from there as your other hits do. Critical hits stay out of the
  average. Those of other players are orange at 38 points, where their other hits have 29.
- The numbers of other players take turns at three places for each target. They shrink between 10 and 20 m from you, down
  to 60% of their size, and fade between 12 and 22 m (`FromAfar`). A fight of thirty players further off stays readable
  by the health bars.
- A miss shows the word in gray, at 42 points for your blows and those at you, and at 25 for the rest.
- Damage to you, healing and levels land at 1.25 times their size, settle within 0.18 s and rise from 0.3 s to
  1.5 s.
- The font is rasterized at eight sizes for hits and misses, and the vertices are scaled for the landing.

  ![The white number of a hit, the larger orange one of a critical hit and the word Miss, beside a stag that a player strikes with a sword](screens/damage-numbers.webp)

- A dead monster loses the nameplate, and a bot hunting it thinks again as soon as a world shows it
  dead, which stops it swinging at the body.

## Your moves, before the server answers { #your-own-moves-before-the-server-answers }

The server decides where everyone is, which alone would move you a round trip after a key press,
a noticeable lag at 150 ms. The client walks you at once by the server's rules, and the server's
answer corrects it.

<!-- diagram: moves -->

| Where | What |
|---|---|
| Client | Sends the keys once per server tick, 20 a second, numbered from 1 |
| Server | Applies a player's numbered inputs in order, one a tick, before the world steps. It keeps a few that arrive together and drops the oldest past five. A slow client frame sends two or three at once, which makes more than three waiting a sign the server has fallen behind the client, and it skips one a tick until caught up. Inputs arrive as fast as they go out, which would keep a queue a burst filled full, and when two or more waited at the start of each tick for a second, it drops one |
| Server | Starts a walk to a clicked place (`walk_to`) with the first numbered input after the click while movement keys from before it are held or queued, because these would cancel the walk (`Inputs::WalkTo`) |
| World | Carries, in all datagrams, the last input the server applied (`acked`), whether the server moved you that tick (`steered`), and where you are |
| Client | Shows the round trip, from sending an input to the world that says it was applied, under the minimap, or in that place with the minimap off |

An input is a request kept as data. The client sends it, the server queues it until the tick for it, and the
client replays it over the worlds from before it was applied. The
[Command](https://gameprogrammingpatterns.com/command.html) chapter of Game Programming Patterns
describes networked games that way. Where the chapter gives a command an `execute()` method,
`protocol::Input` is a message and the server has the code that carries it out (`Inputs::Apply`).

- The client walks you with each tick's keys as it sends them, using `WalkAlong` from
  `server/world/walking.h`, which the server walks players with. Both link it as a library, built
  without fused multiply-add like the rest, with steps that land on whole millimetres, which makes a
  step come out the same on both sides (see [Places in whole
  millimetres](#places-in-whole-millimetres)).
- A walk backwards is a flag of the input (`Input.back`). The server and the prediction derive the speed and the
  facing from it with `Backs` in `server/world/air.h`
  ([Walking and running](movement.md#walking-and-running)). In packed positions such a player has the motion of
  the last full entry, as someone in a skill does, since the two bits of `PackGait` name standing, walking and
  running.
- The input of a swimmer or a flyer has a vertical part (`Input.rise`, from -1 to 1), which the client
  predicts along with the direction. Without a direction, a swimmer still floats up and drifts with the current, which
  the prediction and `Prediction::Lead` apply as well ([Swimming](movement.md#swimming)).
- A jump is a counter of presses and whether the key is held (`Input.jumps` and `Input.jump`). The counter
  repeats in the next inputs, which gets a press through when the input it came with is skipped. The
  player's part of a world has the exact state (`Air`, in millimetres) in the air, and on foot when the place isn't
  at whole centimetres. The client replays the inputs from there, and the jump runs in the code that both
  share (`Move` in `server/world/air.h`). How tired a mount with wings is (`World.tired`) comes on foot as well,
  while it recovers.
- A dash is a counter of presses as well, with the direction in radians (`Input.dashes` and
  `Input.dash_yaw`). The player's part of a world has the seconds left of the dash and of the cooldown (`Dash`), and
  the client replays the inputs from them. On the client a dash starts from the place drawn in the frame
  before, with the correction spread over two ticks, which keeps the longest step of a frame under 1.2 m at 60
  frames a second. A correction during a dash closes in the same way up to 8 m (`kDashed`), since the server
  can start or refuse one that the client didn't expect.
- A player in the air or in a dash whose input is late waits there for up to four ticks
  (`Inputs::kMostDry`), since the tick would otherwise run without their keys and end elsewhere than on their
  screen.
- On each world, `client/net/prediction.h` puts you where the server has you after the last applied input
  and walks you again through the inputs it hasn't applied. When the two agree, your position holds.
  When they differ, the server wins, and the correction closes at an even pace over 0.1 s, two
  ticks, unless it is a jump of 2 m or more, as through a gate.
- The prediction turns you past other players as the server does, with their places in the last snapshot
  ([Soft collision](movement.md#soft-collision)).
- While the server moves you (along a walk you asked for, up to a monster, with a skill, or while
  you're dead), your keys don't walk you on the client either, and the server's worlds move you. Each closes
  over two ticks, which keeps you moving at the server's speed with a world up to a tick late, where a fade
  that slowed towards the end pulsed 20 times a second.
- You're drawn where the prediction has you, plus the part of a tick that has gone by since the last
  one, walked with the keys held now (`Prediction::Lead`), while everyone else is drawn a moment in
  the past (below). The camera follows you, and drawn at the last tick alone, you held still on the
  screen while the world around you jumped 20 times a second, at any frame rate.

In formulas, the newest world has the state $s_a$ of the player after the input with the number $a$, and the inputs
$u_{a+1}, \dots, u_n$ are still on their way or wait on the server. With $f$ for a step of `Move`, which the server and
the client share, the prediction $\hat{s}_n$ is the state after all of them.

$$
\hat{s}_a = s_a \qquad \hat{s}_k = f(\hat{s}_{k-1}, u_k) \quad \text{for } k = a+1, \dots, n
$$

The error $e$ is the place drawn before that world came less the place of the new prediction. With $\hat{x}$ for the place
of the prediction and $\ell$ for the way of the part of a tick since then, the place drawn $t$ seconds after the world
closes the error over 0.1 s (`kClose`).

$$
x(t) = \hat{x} + \ell(t) + e\, \max\left( 0,\; 1 - \frac{t}{0.1\text{ s}} \right)
$$

To try it, delay the server's packets with the `netem` service above and walk.

## Everyone else, a moment in the past

Worlds come 20 times a second, though unevenly, since one can be late, two can come together, and
over UDP one can be lost. Drawing units where the newest world has them shows that as a stop and a
lurch. `client/net/interpolation.h` instead draws everyone else as they were a moment ago, between two
worlds the client already has.

- It keeps the last second of worlds, each with the send time on the server clock and the arrival
  time on the client clock. A world's later parts fill it in as they arrive.
- The two clocks needn't agree. The world that arrived quickest gives the best offset between them,
  as the others were held up on the way by that much more.
- Everyone else is drawn a delay back on the server clock, between the two worlds on either side of
  that time. The delay follows the link (`Interpolation::Wanted`). For each of the last 80 worlds the
  client takes how long after the send time of the world before it that world came, less the quickest
  trip, since until then the world before it is the newest there is to draw. The third longest of
  those, found by [selection](https://algs4.cs.princeton.edu/25applications/), and 4 ms on top is the
  delay, between 60 ms (`kLeastDelay`) and 150 ms (`kMostDelay`). An even link gives
  60 ms, a lost world 100 ms and more once it happens more than twice in four seconds.
- The drawing clock goes at most 5% faster or slower than the server clock while it closes on a new
  delay, which changes a run of 5.2 m/s by 0.26 m/s at most. It takes 0.8 s to give up the 40 ms between the delay it
  starts with and that of an even link. It goes over at once in the first second of worlds, when the
  delay is 100 ms (`kDelay`), and when it is more than 0.25 s off, as with another server's clock.
- In formulas, world $i$ has the send time $S_i$ on the server clock and the arrival time $R_i$ on the client clock. The
  offset $o$ comes from the quickest world, and $w_i$ is the time from the sending of the world before until world $i$
  was there.

$$
o = \min_i (R_i - S_i) \qquad w_i = (R_i - o) - S_{i-1}
$$

- With $w_{(3)}$ for the third longest of the last 80, the delay $\delta$ and the time $t$ on the server clock that is drawn
  at the client time $c$ follow from them.

$$
\delta = \text{clamp}(w_{(3)} + 4\text{ ms},\; 60\text{ ms},\; 150\text{ ms}) \qquad t = c - o - \delta
$$

- A unit at $x_i$ in one world and $x_{i+1}$ in the next is drawn on the straight line between them.

$$
x(t) = x_i + \frac{t - S_i}{S_{i+1} - S_i} (x_{i+1} - x_i) \quad \text{for } S_i \le t \le S_{i+1}
$$

- When no world is newer than that time, as when the next one is lost, the last two carry units on
  the way they were going for two ticks at most, after which they wait.
- You follow the prediction (above) and are drawn now, while everyone else is drawn 60 to 150 ms ago,
  which is the cost of smooth movement.
- A unit is drawn between the last world it came in at or before that time and the first after it.
  One the budget (below) held back from a few worlds therefore walks on in a straight line between
  the worlds it came in. The client leaves held-back units out of a world's snapshot, since the copy
  of their places is stale. Without a later world, a held-back unit is carried on for up to 0.5 s past the
  last world (`kMostHeld`), then waits there, as the next world can be a while. Once that world arrives the
  unit is drawn between two worlds again. A unit the client has unchanged stands where it is in
  all worlds.
- One that turned or stopped while it was carried on is somewhere else than it was drawn. The client
  keeps that difference and closes it over about a quarter of a second (`Interpolation::Eased`), since a
  jump within one frame would show. A difference of 1.5 m or more (`kMostWrong`) is a leap,
  such as through a gate, and is drawn at once. So is a move faster than 60 m/s (`kLeap`) between two
  worlds, such as a monster coming back at home.
- A unit faster than 12 m/s (`kSteady`), as in a [dash](movement.md#dashing), is carried on by 1.5 m at most,
  since it slows down within a few worlds.
- `Player.dashes` counts the dashes of a player. A client that sees it grow poses the dash as soon as the
  player it draws, who is a moment in the past, moves at more than 12 m/s (`SetOff` in
  `client/figures/animator.cc`).

### Slow motion on a death

The world slows down for a player who dies, on their client alone (`client/net/slow_time.h`). The server keeps
sending 20 worlds a second at that time, which wait in the client until the drawn time reaches them.

- The drawn time runs at a quarter of the usual speed as the player dies (`kSlowest`) and eases to 0.65 (`kEases`)
  over three seconds (`kLasts`), in which the body falls and crumbles. The client is then 1.65 s behind.
- It catches up at up to 1.5 times the speed (`kCatchesUp`) behind the darkened screen, and is level with the
  server about 7.5 s after the death, before the 10 s of the respawn wait are over.
- The interpolation takes the waiting worlds with the time of the slowed clock, which leaves the delay as it
  was. Figures, effects, telegraphs and combat text move by the slowed step of the frame, and an event waits
  as long as the world it belongs to.
- The camera, the chat, the health bar and the countdown of the Respawn button stay at full speed.
- A player who comes back sooner goes to the newest world at once, in the dark frame of the death screen.

## Only what's changed

A world leaves out what hasn't changed since the newest world the client has. A player standing in a crowd
costs a few bytes that way, while whole units 20 times a second would cost as much as for one who walks
through it.

- Inputs carry which of the last worlds the client has whole, with all their parts, by their send
  times. `seen` is the newest and `seen_before` has up to three before it, for a slow frame or a lost
  world. Bots send them per tick, as clients do.
- For each part of a unit the server keeps a hash and 32 bits (`Remembered` in
  `server/net/remembered.h`), for the reasons in
  [decision 66](decisions/0066-a-units-place-goes-apart-and-a-world-is-its-changes-alone.md). 31 of the bits
  are the last worlds sent to the client, and say which of them had the part as it is. The top one is set
  once one of those worlds came whole, from when on the client has the part. The units are hashed once a
  tick as they're serialized, and a client's units are kept in the order of their keys. As some come and
  go, `Follow` walks along them and those in view, as
  [mergesort](https://algs4.cs.princeton.edu/22mergesort/) goes through two sorted halves to merge them.
- A place that changed goes until a world with it has come, 20 times a second while the unit moves. A
  name or the rest goes once, and again if the world with it turns out to be lost, which shows when a later
  one came whole and that one didn't. In the player's fight it goes per tick until it has come.
- A unit whose place alone changed goes as four numbers in `moved_players` or `moved_monsters` (`PackMoved` in
  `common/protocol/parts.h`), about 7 bytes against 35. They are the id as the gap from the one before
  it, an `x_cm` and a `z_cm` from the world's origin, and a gait that packs the yaw to 1.4 degrees with
  whether the unit stands, walks or runs, and with the storey in a [castle](castles.md#storeys) or the
  height under the water in centimeters (`PackGait`, `Player.height_cm`). A player on foot or at the
  surface has a height of 0, which takes no bytes, and a diver's makes the gait three bytes long in
  place of two. The first id of a list is whole and
  below zero, because protobuf joins the lists of a datagram into one.
- Once the client has a world from this copy of the land, worlds are changes alone (`changes`), and it
  keeps the units a world leaves out as it has them. Those that went out of view go by their ids in
  `gone_players` or `gone_monsters`, until a world that says it has come.
- Before that, a unit the client has unchanged goes by id in `still_players` or `still_monsters`,
  and in a whole world, a unit in neither list and not held back by the budget (below) is gone.
- A world older than the last 31, or one from another copy of a land, which has other ids, is no
  help, and all units go whole. So they do to a client that reports no world.
- Lists lead the world, in pieces of at most 128 ids (`kMostIds`) or 32 moved units (`kMostMoved`),
  which fill up datagrams however many there are. `Split` leaves room in a datagram for the client's
  part at the real size, 60 bytes or so.
- Each client gets a separate world this way, and the clients in a cell can't share their datagrams.

| Message | Field | What |
|---|---|---|
| `Hello` | `changes`, 2 | The client takes moved units and worlds of changes. Without it, as from a client up to 0.118.62, the server sends changed units whole and the others by their ids |
| `Input` | `seen_before`, 54 | How long before `seen` the other worlds that came whole were sent, in microseconds, up to three |
| `World` | `moved_players`, 40, and `moved_monsters`, 41 | Four numbers for each unit whose place alone goes, packed as above |
| `World` | `changes`, 42 | The units near you that this world leaves out are as the client has them |
| `World` | `gone_players`, 43, and `gone_monsters`, 44 | Those the client may have that are no longer near you, by their ids |

A client from before these fields plays on a server that has them, since it doesn't set `changes`, and
a client that has them plays on an older server, which ignores `changes` and `seen_before`. Places of
held-back units went in the fields 38 and 39 for a time between releases, which are reserved now.

With 40 bots on one machine (`nanommo_bot localhost localhost 40 5 1 udp`), leaving out unchanged units
took what the server sent from 16.8 KB a second to a client to 7.6 KB, by `nanommo_bytes_sent_total`.
Sending places apart takes a crowd of 106 that walks round the player from 50 KB a second to 18, and
the worlds from three or four datagrams to one
([Benchmarking](benchmarking.md#what-a-crowd-costs-and-how-it-looks)).

### Drops

What lies on the ground doesn't move, and it goes over TLS in `World.drops` when it changes, apart from
the worlds, to a client with `Hello.drops`. A drop that lies still is left out of the comparisons that
a server makes per client.

| Message | Field | What |
|---|---|---|
| `Hello` | `drops`, 3 | The client takes `World.drops`. Without it, the server sends all items near the player once a second in `World.ground`, 33 |
| `World` | `drops`, 45 | A `Drops`, alone in the message |
| `Drops` | `fresh`, 1 | The list starts over, as after joining or in another land |
| `Drops` | `items`, 2 | New drops, and those of a stack that shrank, as `GroundItem` |
| `Drops` | `taken`, 3, and `takers`, 4 | Drops that a player took, and that player at the same index, for the flight to them |
| `Drops` | `gone`, 5 | Drops that expired, or that are out of the cells around the player |
| `GroundItem` | `stack`, 2, or `gold`, 8 | What it is. The serial of an item stays on the server |
| `GroundItem` | `owner`, 9 | The player who earned it, for the first minute |
| `GroundItem` | `age`, 10 | Tenths of a second since it fell, from which the client counts on |
| `GroundItem` | `monster`, 11 | The monster it hops out of, in the first second |
| `ItemAction` | `pick_up`, 5, and `pick_up_all`, 6 | A drop by id, or all in reach |
| `ItemAction` | `drink`, 7 | A healing potion from the bag, which the [server picks](items.md#potions) |

- A client has the drops of the 5×5 cells around the player's cell, as it has the units of those cells
  (`Near`). `DropNews` (`server/net/drop_news.h`) makes the message for a client from the changes of the
  land in this tick, and from the cells that came into view when the player crossed into another one.
- With the frame, a drop takes 31 to 39 bytes as it falls and 14 as it's taken. One that comes into view
  with others takes 23, and one that lies still takes none.
- A client in the middle of a hundred who hunt there gets 0.7 KB a second when 20 drops fall and are
  taken in a second ([Measurements](measurements.md#drops-on-the-ground)).

## A budget for each client

Leaving out unchanged pieces saves little in a moving crowd. Spread bots walk constantly and the
monsters they meet fight, which changes nearly all pieces each tick, and a client got them all whole
however many datagrams that took, a player 90 m off as often as one beside them. With 500 bots a
client got 170 KB a second, and at 1,200 the server spent 31 of the 59 ms a tick sending datagrams. A
client's world now works to a budget, as Ryzom Core's frontend does
([decision 52](decisions/0052-each-clients-world-takes-its-nearest-first-under-a-budget-of-bytes-a-tick.md)).

- A world carries at most 2,400 bytes of players and monsters a tick (`kBudget` in
  `server/net/budget.h`), two datagrams, 48 KB a second. A moved unit counts as 7 bytes (`kMovedSize`).
  Lists of ids, the client's part in each datagram and the NPCs (once a second) don't count.
- For each tick a part of a unit waits, because the client lacks it as it is, the priority grows by
  `Growth`, after Olivier Cado's 2002 design of Ryzom's frontend, where $d$ is the distance from the player
  in millimetres. The place has one priority, and the name and the rest share another. Whatever goes
  starts again from zero.

$$
p \leftarrow p + \frac{10000}{\max(d, 100)}
$$

- When places go once their priority reaches about $P$, a unit at the distance $d$ waits for about $P d / 10000$ ticks.
  A unit twice as near therefore goes twice as often, up to once a tick.
- With room for all, all go. Otherwise the places most owed go first, for three quarters of what the
  fight leaves, and then the units whose name or rest is most owed go whole until the budget is spent.
  The last of them may overrun it, which lets a unit of whatever size go. At the full budget that is
  about 260 places a tick, and with less than a quarter waiting to go whole, places take up the slack.
- The player's fight goes regardless of the budget and is counted against it first. That covers the
  player's unit, the monster and player they've picked, a monster coming for them, a player who
  has picked them, and a monster using a skill whose shape reaches them, which lets them see it in
  time to step out.
- Units whose place the budget holds back go by their ids in `held_players` or `held_monsters`. The
  client keeps those as it has them and draws them walking on (see [Everyone else, a moment in the
  past](#everyone-else-a-moment-in-the-past)). A unit that has yet to go for the first time in this
  copy of the land isn't in the lists, as a unit with that id would be one from another copy.
- A held-back part doesn't count as sent, and goes in turn.

| Message | Field | What |
|---|---|---|
| `World` | `held_players`, 31, and `held_monsters`, 32 | The players and monsters near you that moved and that the server held back from this world for the budget, by their ids. The client keeps them as it has them, still near you |

With 500 bots spread over the island, on an Apple M4 Pro, a client gets 63 KB a second, down from
170, and with 1,200 the server sends 61 MB a second, down from 177
([Measurements](measurements.md#what-the-budget-saves)). There the budget holds back about two thirds
of the players and monsters in a world. With 10 bots, or 100 at war, it holds back next to none.

### A million pairs a tick

With 1,000 players in one field, each client is compared with each of the others 20 times a second. `Chooser`
(`server/net/budget.h`) and `Remembered` do that on arrays, in 10 ns for a pair on an Apple M4 Pro
([Measurements](measurements.md#what-choosing-in-arrays-saves)).

- An array has one property of all units in view, such as the hash of their place or the priority, in the order of
  their keys. Those that are the same for all clients in a cell are built once a tick (`InView`).
- A loop does one step for all units and has no branches. Yes or no is a `Mask` of 32 bits, all ones or all zeros, which
  is as wide as a hash or a priority. Clang and GCC turn such a loop into instructions that work on four units at once.
- Which places go is a [selection](https://algs4.cs.princeton.edu/25applications/) without moving the priorities.
  `BarFor` guesses how high one has to be and counts those above it, about ten times. Partitioning them, as
  `std::ranges::nth_element` does, mispredicts a branch for about half of the units.
- The whole units come off a heap. About twenty fit where hundreds wait, and `BarFor` leaves out most of the others
  before it is built.
- `Chooser` keeps the arrays from one client to the next, which saves about 35 allocations for each of them.

## A client that stops reading

A session queues what it sends a client over TCP in an outbox until the socket takes it. A client
that stops reading would grow that queue, and the world's memory with it, so a session lets the
client go once over a megabyte waits (`kMostWaiting` in `server/net/session.h`). The world logs the
player it let go and counts it in `nanommo_clients_stalled_total` ([Monitoring](monitoring.md)), and
the player is saved as on a normal quit.

## A duel's messages

A duel ([Duels](duels.md)) lets one client's input hurt another player. The server keeps
that to the two who accepted, and checks the rest as it does a trade.

| Message | Field | What |
|---|---|---|
| `Input` | `duel`, 19 | An ask by name, a yes, a no or a yield, once, over TCP |
| `Input` | `target_player`, 20 | The picked player, with each input, beside the monster `target`. The world keeps it for the opponent in a started duel, or an enemy at war (below), and drops it otherwise |
| `World` | `duel`, 27 | The opponent by name and id, the stage, the countdown in milliseconds and the flag. Sent alone, over TCP, to both sides, when asked, at each second of the countdown, at the start and at the end, the last with the opponent empty |
| `Player` | `target_player`, 16 | During a skill in a duel, the player it's aimed at, which lands the fx on them on all screens, as `target` does for a monster |
| `Input` | `drawn`, 21 | With each numbered input, the server-clock time in microseconds at which the client was drawing everyone else. A blow on the opponent is checked against where they were then (below) |

## A friends list's messages

| Message | Field | What |
|---|---|---|
| `Input` | `friends`, 74 | A `FriendAction`, to add or remove someone by name or to read the list again, once, over TCP |
| `World` | `friends`, 62 | The list, sent alone, over TCP, at login and as it changes. A client from before it takes the message for a world older than the one it has, and drops it |

[Friends](friends.md#from-a-click-to-the-list) has what happens in between.

## A guild bank's messages

| Message | Field | What |
|---|---|---|
| `GuildAction` | `deposit`, 12 | Aurei to put in the bank, once, over TCP |
| `GuildAction` | `withdraw`, 13 | Aurei for the leader to take out, once, over TCP |
| `Guild` | `bank`, 5 | A `GuildBank`, with the `gold` as MySQL has it and the `log`, newest first. An entry has the name of the player, the aurei, above 0 for a deposit, and `at` in seconds since the epoch, which is 0 for a deposit on the way |

The guild comes again as aurei move. `Inventory.bank_moves`, 5, is for saving and left out of the bag that a
player gets ([Aurei in a guild's bank](saving.md#aurei-in-a-guilds-bank)).

## A war's messages

A guild war ([Guild wars](guilds.md#guild-wars)) lets the players of two guilds hurt each other
outside a duel, which makes the world keep `Input`'s `target_player`, 20, for a player of the guild at
war with yours too, with blows checked as in a duel (below).

| Message | Field | What |
|---|---|---|
| `GuildAction` | `war`, 11 | A leader's ask, by the other guild's name, or a yes, which asking back also is, once, over TCP |
| `Guild` | `war`, 4 | The guild's war, a `GuildWar`, with the enemy guild by name, `kills` and `enemy_kills` from your side as MySQL has them (a few seconds behind), and `left`, the seconds left, which the client counts down from. Empty without a war |
| `Guild` | `last_war`, 6 | The latest war that ended at least ten seconds ago, a `GuildWar` with the final kills and `ended`, the end in seconds since the epoch. The client announces the result when it gets a newer one than before (`WarNews::Decided`) |

The news comes as the war starts, as the score moves, as it ends and as the result is known, since the world
reads the wars at five-second intervals. A kill is a line from nobody in both guilds' chat on `CHANNEL_GUILD`, which the
client shows in green after `[Guild]`.

## What crafting sends

Crafting ([Crafting](crafting.md)) changes the bag, which the server checks as it does a bag
move, while the client names the recipe and leaves the rest to the server.

| Message | Field | What |
|---|---|---|
| `Input` | `craft`, 22 | A `CraftAction` with `start`, a recipe by id, or `stop`, once, over TCP. Three at once, then one a second |
| `Quests` | `professions`, 5 | Your experience per profession, by the number in `recipes.Profession`, which comes with your quests as `World`'s `quests`, 17, at the revision a craft moves them to. The client works out your levels from it as the servers do |
| `World` | `crafting`, 29 | While you're making something, a `Crafting` with the `recipe` id and `done`, the milliseconds spent on it, from which the client fills the bar using the recipe's seconds from the client's content. In your part of all worlds, as `respawn` is, up to 15 bytes, which datagrams leave room for. Empty while you're idle |

The result goes into the bag, which is sent as usual once the revision moves. Success or the reason
for a failure is a line from nobody.

## What fishing sends

Fishing ([Fishing](crafting.md#fishing)) goes as crafting does, with the client naming the place in
the water and the server checking the rod, the reach and the water, and drawing the catch.

| Message | Field | What |
|---|---|---|
| `Input` | `fish`, 41 | A `FishAction` with `cast`, a `Position` in the water, or `reel`, once, over TCP. Casts and reels share crafting's limit, three at once, then one a second |
| `Player` | `fishing`, 19 | While the player's line is out, the `Position` it went in at, which all clients near them draw the line and float to. Absent otherwise |

The bite, the catch and the fish that got away are lines from nobody, and the poses go as skills do,
in `Player`'s `skill`, which the client knows from the `fishing` poses of the skills file. The catch
goes into the bag, and the experience in Fishing comes with the quests' `professions`, as a craft's
does.

## What harvesting sends

A client works out where the resources of a land are from the seed ([Harvesting](crafting.md#harvesting)), as the
server does. The messages name a node by id, which has the plant of the resource in the upper 8 bits,
numbered over all lands, and the square of the land in the lower 24.

| Message | Field | What |
|---|---|---|
| `Hello` | `harvests`, 4 | The client takes `World.harvests`. Without it, the server leaves that message out |
| `Input` | `harvest`, 62 | The node to harvest, once, over TCP, under crafting's limit of three at once and then one a second |
| `World` | `harvests`, 48 | A `Harvests`, alone in the message and over TLS, when it changes |
| `Harvests` | `fresh`, 1 | The list starts over, as after joining or in another land |
| `Harvests` | `gone`, 2, and `back`, 3 | The nodes that were harvested, and those that grew back |
| `World` | `harvesting`, 49 | While you're harvesting, a `Harvesting` with the milliseconds `done` and those that it `takes`, in the player's part of all worlds, as `crafting` is |
| `Player` | `harvesting`, 27 | The node that a player harvests, to which the clients draw the chips and the petals. The `weapon` is the tool meanwhile |

- A client hears of the harvested nodes of the whole land it is in, or of all [joined lands](worlds.md#joined-lands).
  `HarvestNews` (`server/net/harvest_news.h`) makes the message from the changes in a tick.
- The pose of a swing goes as a skill does, in `Player`'s `skill`. The reason for a refusal, what a harvest
  gave and what didn't fit in the bag are lines from nobody.

## What sitting sends

| Message | Field | What |
|---|---|---|
| `Input` | `sit`, 75 | The id of the seat ([Sitting down](movement.md#sitting-down)), once, over TCP, three at once and then one a second |
| `World` | `seat`, 63 | The seat that the player sits on, is on the way to or gets up from, in the player's part of all worlds. The client leaves out the prediction meanwhile |
| `Player` | `emote`, 22 | The pose on the seat, which others see beside the position |

Getting up has no message, since the movement keys, a jump, a dash, a `walk_to`, an attack and a skill do it. The reason
for a refusal is a line from nobody.

## A character's looks

Looks are chosen once, at character creation ([Making a character](gameplay.md#making-a-character)), and go as
small numbers in a `Looks`. They are `build`, a place in the rig's builds, `skin`, `hair_color`, `hair`,
`eyes`, `eye_lines` and `mouth`, places in the figures file's lists. Clothes come from the items a player wears.
Clients wrap each place round to the length of their lists, which makes all numbers draw as a real look, the same on
all clients in a world, and leaves the servers to check that it fits the column
([Accounts](accounts.md#characters)).

| Message | Field | What |
|---|---|---|
| `LoginRequest` | `looks`, 13 | With `create_character` and the name, the chosen looks. Absent, as from a bot, the character's id picks them |
| `CharacterListing` | `looks`, 9 | Each character's, for the characters screen to draw them in, unless it predates looks |
| `Player` | `looks`, 17 | Of everyone near you, with the name as they come into view, which the client keeps as it keeps the name. A player with a name and no looks predates them. Your part of a world leaves them out, as it does your name |

## Giving up a quest

The quest log (T) gives up a quest ([Quests](quests.md)) without an NPC, which leaves the
client to name the quest.

| Message | Field | What |
|---|---|---|
| `Input` | `give_up`, 23 | A quest you're on, by the id in the quests file, once, over TCP. The world removes it with the kills counted for it, and your quests come again as `World`'s `quests`, 17, at their next revision. Zero, the default, gives up none |

Giving up a quest you're not on, or one already turned in, gets a line from nobody.

## Hearing someone out

A quest can ask for people to meet ([People to meet](quests.md#people-to-meet)), and the client
says when the player has read all pages of one.

| Message | Field | What |
|---|---|---|
| `Input` | `hear`, 56 | The NPC by id and the quest by the id in the quests file, once, over TCP. The world counts the person as met, and your quests come again as `World`'s `quests`, 17, at their next revision |
| `Quests` | `on`, 1 | Progress by quest id, which is a number of kills, or a mask with a bit per person met |

A person out of reach, met before or in a later stage gets a line from nobody. An older server ignores
the field.

## Watching a cinematic

The client starts a [cinematic](cinematics.md) by the player's quests and says when it begins and ends.

| Message | Field | What |
|---|---|---|
| `Input` | `watch`, 63 | The cinematic by id, once, over TCP, and 0 at the end. The world marks it as watched, shelters the player while it plays ([While it plays](cinematics.md#while-it-plays)), and your quests come again as `World`'s `quests`, 17, at their next revision |
| `Quests` | `flags`, 4 | Has `watched_<id>` for each cinematic that the player has watched |

An older server ignores the field, which leaves the player without the shelter.

## An NPC that walks

NPCs walk rounds and stop for players ([Rounds](npcs.md#rounds)). The server sends an `Npc` once a second
and at each change of the leg, and the client moves it along the leg in between.

| Message | Field | What |
|---|---|---|
| `Input` | `talks_to`, 58 | The NPC whose window is open, or the animal that the player walks to, by id, in each input while it is. The NPC stops, turns to the player, and goes on 4 s after the last one |
| `Npc` | `to_x_cm`, 13, and `to_z_cm`, 14 | The corner it walks to in a straight line, from `x_cm` and `z_cm` |
| `Npc` | `arrives_in`, 15 | Milliseconds until it is there. Absent for one that stands |
| `Npc` | `heeds`, 16 | The player it has stopped for |
| `Npc` | `tells_stories`, 17 | Whether it answers `Input.talk` with a story, which takes a server with a [storyteller](ai/storyteller.md#turning-it-on) |

A client from before these fields shows an NPC at the last place sent, which moves once a second.

## A faction's messages

A player swears to a faction once, at the herald of that faction ([Factions](factions.md#factions)). The client names
the herald, and players near see the faction as they see a guild.

| Message | Field | What |
|---|---|---|
| `Input` | `enlist`, 24 | A herald, by the NPC's id, once, over TCP. The world checks it as it does a trainer, for an NPC in your land, within talking reach, who is a herald, and for you to be in no faction yet. Zero, the default, swears to none |
| `Player` | `faction`, 18 | The faction id, from the factions file, of players near you, with the name as they come into view or it changes, which the client keeps as it does a guild. A player with a name and no faction is in none. Your part of a world leaves it out, as it does your name |
| `Arg` | `faction`, 11 | A faction in a server sentence, by id, which the client names in the player's language, in the context `faction 1` |

A refusal (not a herald here, too far away, or sworn already) is a line from nobody. A faction is a
byte or two in a player's piece of a full world, and absent from the worlds between.

## Campus Martius's messages

A sworn player goes to their world's Campus Martius by their faction's herald
([Campus Martius](factions.md#campus-martius)). Campus Martius is another instance of the world, and the
player goes there and back with a `Move`, as in a handover ([Worlds](worlds.md#campus-martius)).

| Message | Field | What |
|---|---|---|
| `Input` | `march`, 25 | A herald, by the NPC's id, once, over TCP. The world checks it as it does an oath (an NPC in your land, within talking reach, who is a herald, with you alive and sworn to the herald's faction), then that Campus Martius is open, as Consul has it, with over a minute left, and with lobbies, over a minute of them left. Zero, the default, goes nowhere |
| `Input` | `through`, 55 | The gate to go through, once, by the place in the world file of the land it leads to. The first land has the place 0, which makes the field `optional`. The world checks the gate, the distance and the storey, and that you are alive ([Lands](worlds.md#lands)) |
| `Input` | `lobby`, 42 | Beside a game master's `battle`, the minutes of lobbies before the fight, where 0 opens it without them. Absent, the campus file's `lobby_minutes` |
| `World` | `move`, 15 | A host, a port and a token, as a handover sends, to Campus Martius from the herald, and back to the world as it closes or as the Campus Martius instance stops |
| `World` | `battle`, 30 | While Campus Martius is open, a `Battle` in your part of all worlds, as the sky is, both in the world and in Campus Martius. It has `left`, the seconds left, and in Campus Martius alone `kills` per faction id, `points`, 3, the faction holding each standard by the standard's id in the campus file (none while the warden holds it), `score`, 4, per faction, and `towers`, 5, the towers standing per faction. For an opening with lobbies, `lobby`, 6, holds the seconds to the fight, in the world and in Campus Martius, which are 0 once it has started, and `waiting`, 7, the players in each faction's lobby. Up to 150 bytes, which datagrams leave room for. Absent while closed |
| `Input` | `use`, 73 | A device of the dungeon's current stage, from 1, once. The world checks the stage, that the device isn't in use, the distance and the walls between, and that you are alive (`Delve::Use`) |
| `World` | `dungeon`, 61 | In a dungeon that closes or has [stages](dungeons.md#stages), a `Dungeon` in your part, with `left`, 1, the seconds until it closes, `cleared`, 2, the stages behind you, `lit`, 3, a bit per device in use, `killed`, 4, the monsters killed for this stage, `used`, 5, the device used last, and `uses`, 6, how many uses there were. Absent elsewhere |
| `Monster` | `faction`, 15 | The faction a unit of the field fights for, a standard's guardian or a tower, by id, and none for a warden or other monsters. In all pieces, as it's two bytes on the few that have one |
| `Arg` | `point`, 12 | A standard in Campus Martius, by the id in the campus file, in a sentence such as "$0 has taken the $1.", which the client names in the player's language |

The standards' bosses and the towers go to the clients as monsters with monster ids. The field takes
the ids from the same counter as the world's monsters, which keeps them clear of real monsters' ids,
and they use the monsters' key in `Remembered`, `1 << 32` and the id. The budget sends them as it
sends monsters, and the client draws, picks and frames them, shows their skills and puts up their bars
as for a boss, with their faction as their one addition to the protocol. A tower goes as a monster of
the Tower kind, with the place and the health, and as dead once it has fallen, which makes the
client draw the stump and stop picking it. It fights and reaches no one, which keeps it out of all
fights but that of whoever picked it. Their EnTT entities stay on the server, since EnTT gives a
destroyed entity's index to the next it makes, and a guardian that rises in a warden's place has a
new id.

A refusal (wrong faction, closed, a minute or less left, a minute or less of lobbies left, or a
fight under way after lobbies) is a line from nobody. Input a player sends after their `Move`,
before they've left, is dropped, since the other instance plays them by then. A hello without a `Move`
is under [Anti-cheat](anti-cheat.md#what-the-server-checks).

## Blows where the attacker saw them

A client draws everyone else 60 to 150 ms in the past (above), and the keys reach the server a round trip
after the world they answer left it, which means the target has moved on from where the attacker saw
them by the time a blow lands. At the speed $v$, with the round trip $R$ and the delay $\delta$ of the drawing, they are
this far on.

$$
\Delta x = v\, (R + \delta)
$$

Running at 5.2 m/s with a round trip of 50 to 200 ms and the 60 ms of an even link, that is 0.6 to
1.4 m, against a sword reach of 1.6 m, enough for a blow that looked in reach to miss and one that
looked out of reach to land. The server makes up for it (lag compensation) for blows in a duel or a
war.

- A World keeps where the players were after each step for the last second, by the step clock
  (`server/world/history.h`), and gives where they were at a time in that second, between the ticks on
  either side, which a [binary search](https://algs4.cs.princeton.edu/31elementary/) finds.
- A numbered input carries when, on the server clock, the client was drawing everyone else (`drawn`),
  by the clock offset and the delay of that client (`Interpolation::Drawn`). As the input
  is applied, the server takes how far behind the server clock that is.
- A player's blows on their duel opponent or an enemy at war are checked against where that player
  was that long before, for the reach and the arc, while the aim and the run-up go by where the
  picked player is now. The history is read alone, and no one is moved.
- The history has the height of a swimmer too, which leaves one who had dived out of reach at that time
  out of reach.
- The server believes at most 200 ms (`kMostRewind`), which covers a round trip of up to 140 ms
  on an even link, where a client draws 60 ms in the past, and of 50 ms at the most a client draws
  behind. A time further back counts as 200 ms, and a time ahead of the
  server clock counts as now, as does an input without one, such as a bot's. With $T$ for the server clock and $t$ for
  the time that the input was drawn at, the target is tested where it was at $T - r$.

$$
r = \text{clamp}(T - t,\; 0,\; 200\text{ ms})
$$

- A monster is hit where it is, since a blow pushes and throws it from there. It stands still to swing
  and comes to whoever hurt it, which keeps where a client drew it a moment ago near enough.

The cost falls on the player who is hit. Running off, out of reach on their screen, they can still
be hit where they were up to 200 ms before, 1.04 m behind them at a run. What a modified client gains by
claiming the maximum is under `stale` in [Anti-cheat](anti-cheat.md#the-red-team-client). Over a round
trip of 100 ms, a player still has to lead a runner a little, as before.
Why it is 200 ms, and duels alone, is
[decision 34](decisions/0034-duel-blows-are-checked-where-the-attacker-saw-the-target.md).

To try it, delay the server's packets with the `netem` service, start a duel, and have the other
player run out of reach as a blow comes.

## The sky

A player's part of the world carries the sky over their land, `World`'s `sky` (28), with the time
of day, the weather with a strength and the wind ([Graphics](sky.md#day-and-night),
[decision 0037](decisions/0037-the-server-owns-the-sky.md)). The server computes it from the wall
clock (`server/world/weather.h`), which leaves no state to keep, and at about 25 bytes it goes in all
worlds, which lets a client that loses one have it again a twentieth of a second later. `Parts` keeps
the newest world's. A game master can pin the time, the weather or the wind over a land with `/time`,
`/weather` and `/wind` ([Game masters](game-masters.md)), which the server keeps as a
`SkyOverride` per land and lays over the clock's sky until released.

## The servers' sentences

What the servers say (a refusal, a guild's news, a drop, a login server error) goes as a `Message` for
the client to say in the player's language
([Translations](translations.md#the-servers-sentences),
[decision 0046](decisions/0046-the-servers-send-their-sentences-as-their-english-and-args-for-the-client-to-translate.md)).
It holds the English, which is the key, with `$0` to `$9`, and the args.

| Message | Field | What |
|---|---|---|
| `Message` | `text`, 1 | The English, with a placeholder per arg, or a plural's English for one |
| `Message` | `plural`, 2, and `count`, 3 | A plural's English for other counts, and the count, which picks the form |
| `Message` | `args`, 4 | An `Arg` per placeholder, in order |
| `Arg` | `number`, 1, `name`, 2, or `phrase`, 3 | A number, a name a player gave or a version, as it is, or a nested `Message`, such as an amount of aurei or the rest of a list |
| `Arg` | `item`, 4, `monster`, 5, `npc`, 6, `quest`, 7, `skill`, 8, `slot`, 9, or `faction`, 11 | Content by id, a monster or an NPC by kind, or a bag slot, which the client names in the player's language |
| `Arg` | `count`, 10 | With an item or a monster, a quantity, "a Bone" or "3 Bones". Absent, the name alone |
| `Chat` | `message`, 4 | A line from nobody, in place of `text`, which is what players say |
| `Chat` | `npc`, 5 | An NPC who speaks, in place of `name`, by kind, as a storyteller does |
| `Chat` | `item`, 7 | The stack a player links in the line, by id with the rolls and the serial, which the client names in the player's language where the text has `[]` ([Item links](chat.md#item-links)) |
| `Chat` | `refused`, 11 | Set on a refusal of what the player asked for, which the client shows in red in the chat ([Chat](chat.md)) |
| `LoginReply` | `version`, 8 | The version of the servers, which a client from before 0.118.64 doesn't read |
| `LoginReply` | `why`, 7 | The reason, as a `Message`, beside `error`, 3, the English text, which a client from before 0.96.0 reads |

A message is about the size of the plain line it replaced, with placeholders where the names were and
a few bytes per arg, and goes over TCP as the lines did.
