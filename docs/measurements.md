# Measurements behind decisions

Each section compares the game before and after a change. The numbers belong to the versions named with them, and
[Performance](performance.md) has those of the current one.

## What the monsters cost

A world times the monsters a tick on the wall clock and counts those that thought (`Thinking`,
`server/world/world.h`). Episode 101 measured them on an Apple M4 Pro, bots on the same machine, with the
servers they need and Prometheus alone running. Before, monsters thought each tick and looked at all
players in their land. After, monsters far from players think once a second and search the cells
round them
([decision 51](decisions/0051-monsters-think-once-a-second-far-from-every-player-and-look-for-players-in-the-cells-round-them.md)).

| Bots | Monsters that think in a tick | Their time in a tick | Their share of the tick | The tick (mean) |
|---|---|---|---|---|
| 10, spread over the island | 242 → 93 | 84 → 96 µs | 6.0% → 6.9% | 1.4 → 1.4 ms |
| 100 at war in the middle of the Meadows, three runs of each | 845 → 211 | 315 → 220 µs | 5.1% → 3.4% | 6.2 → 6.5 ms |
| 400, spread (`load.sh 100 12`), the most at 20 ticks a second | 444 → 152 | 247 → 149 µs | 0.7% → 0.5% | 34.1 → 28.1 ms |
| 1,200, spread, at 2.5 ticks a second | 3,077 → 630 | 1.58 → 0.81 ms | 0.5% → 0.2% | 343 → 365 ms |

Measured apart from the network, with players standing in the Meadows, the monsters' time in a tick
was as follows. Finding the watched cells (`Watched`) took 20 to 50 µs with players spread over many
cells, as they were kept in a `std::set` at the time.

| Players | Before | Thinking less | Both changes |
|---|---|---|---|
| 100 within 20 m of the middle | 54 µs | 26 µs | 18 µs |
| 400 within 20 m | 200 µs | 92 µs | 56 µs |
| 100 within 170 m | 56 µs | 75 µs | 45 µs |
| 400 within 170 m | 197 µs | 231 µs | 100 µs |
| 1,000 within 170 m | 683 µs | 744 µs | 187 µs |

- Thinking less alone (measured earlier that day) took the war's monsters from 326 to 241 µs
  and moved 400 spread bots' from 214 to 241 µs, because the sleepers were cheap monsters in lands
  with one player or none, while those near players still scanned the whole land. Searching cells
  took the 400 to 149 µs.
- With 10 bots the cost stayed level, since a resting monster is nearly free and ten players are few
  to scan.
- The tick's mean did not fall. With 100 at war it rose 0.1 to 0.5 ms in each of three run pairs (one
  after three idle minutes) while monsters took 0.1 ms less, since bots vary per run and those in a
  Crypt copy lighten the Meadows war. With 400 spread it fell 6 ms. Neither is the monsters' doing.
- The server held 20 ticks a second to 400 bots before and after and fell behind from 500. Each 100
  bots took a core.

## What finding what each client has costs

Episode 102 measured the broadcast and delta times as episode 101 did, on the same Mac. The columns
are episode 101's code (each piece looked up in all worlds since the client's), the server change
(one lookup a piece with `Remembered`), and the bots' change added (bots stop copying their whole
world per datagram).

| Bots | Ticks a second | The tick (mean) | The worlds in a tick | Finding what each client has | Sent a second |
|---|---|---|---|---|---|
| 100 at war in the middle of the Meadows | 20 → 20 → 20 | 6.4 → 3.6 → 4.4 ms | 4.8 → 2.0 → 2.3 ms | 3.0 → 0.39 → 0.47 ms | 2.0 → 2.0 → 1.9 MB |
| 400, spread (`load.sh 100 12`) | 20 → 20 → 20 | 35 → 11 → 17 ms | 31 → 7.9 → 13 ms | 20 → 0.96 → 1.4 ms | 58 → 37 → 69 MB |
| 800, spread | 6.5 → 17.6 → 20 | 139 → 49 → 34 ms | 125 → 38 → 26 ms | 86 → 3.9 → 3.3 ms | 61 → 178 → 134 MB |
| 1,200, spread | 2.6 → 6.0 → 12.3 | 328 → 136 → 70 ms | 299 → 110 → 56 ms | 172 → 11 → 6.6 ms | 79 → 119 → 186 MB |

- 20 ticks a second held to 400 bots with episode 101's code, 700 with the server change and 900
  with both. Episodes 20 and 46 measured it to 1,200, before episode 70's delta worlds.
- Lagging bots report older worlds, which made the server look further back per piece. With their
  change the bots keep up, and at 800 the server sends less than with the server change alone.
- At 400 the tick was higher with both changes than with the server's alone, sending 69 MB a second
  against 37. Two runs of episode 101's code differed by more at 400 (31 and 47 ms, another job
  sharing the Mac in one).
- In Tracy at 1,200 bots with both changes, sending takes 39 ms of a 72 ms tick and the delta 6.6 ms.

Versions from episode 46 to 102, built and run by the compose file of each and loaded to 600 bots,
had these mean ticks at 400 bots.

| Episode | 46 | 69 | 70, delta worlds | End of 70 | 82, 83, 90 | 101 | 102, server change | 102, both |
|---|---|---|---|---|---|---|---|---|
| Mean tick at 400 bots | 9.6 ms | 12 ms | 29 ms | 21 ms | 21 to 22 ms | 24 ms | 14 ms | 16 ms |

## What the budget saves

Episode 103 measured client worlds and pieces as before, on the same Mac. The first number is
episode 102's code, where a client got all changed things near it whole, the second a budget of
2,400 bytes of whole players and monsters a tick, the most owed first
([Networking](networking.md#a-budget-for-each-client)).

| Bots | Ticks a second | The tick (mean) | The tick (p99) | Each client's world a second | Held back | Sent a second |
|---|---|---|---|---|---|---|
| 10, spread over the island | 20 → 20 | 1.2 → 1.2 ms | 2.5 → 2.6 ms | 10 → 11 KB | none | 0.1 → 0.1 MB |
| 100 at war in the middle of the Meadows, two runs of each | 20 → 20 | 4.8 → 5.4 ms | 15 → 10 ms | 19 → 17 KB | under 1% | 2.0 → 1.8 MB |
| 100, spread (`load.sh 100 12`) | 20 → 20 | 4.7 → 5.3 ms | 10 → 18 ms | 57 → 46 KB | 8% | 5.7 → 4.6 MB |
| 400, spread | 20 → 20 | 14.7 → 16.1 ms | 26 → 20 ms | 124 → 59 KB | 65% | 50 → 24 MB |
| 500, spread | 20 → 20 | 20.3 → 20.6 ms | 36 → 30 ms | 170 → 63 KB | 65% | 85 → 31 MB |
| 800, spread | 20 → 20 | 34.4 → 33.9 ms | 68 → 40 ms | 175 → 63 KB | 65% | 140 → 51 MB |
| 1,200, spread | 12.4 → 15.6 | 69 → 57 ms | 192 → 75 ms | 147 → 50 KB | 70% | 177 → 61 MB |

- Decision 17 measured 94 KB a second per client at 500 bots in episode 20, counting all traffic,
  before the server sent each client a different world. Counted that way it is 63 now, since a world
  is nearly all of it.
- At 1,200 bots a world is 3.2 KB a tick (three or four datagrams) against 11.9 KB (ten or more).
  From 400 bots up the p99 falls at each step except 1,000, at 73.2 ms against 71.9.
- 20 ticks a second hold to 900 bots before and after, since choosing what goes costs nearly what
  sending the rest did. The delta, with the budget's choice, takes 22 ms of the tick at 1,200
  against 6.5.
- In Tracy at 1,200 bots, sending takes 16 ms of a 60 ms tick against 31, and `split` 2.3 against
  5.3. `Delta` takes 23 ms against 5.5, 6.1 of it `budget` ordering what's owed. The rest goes on
  each piece's priority and name check before it, and on the held pieces after.
- With 10 bots the budget holds back none and changes none. With 100 it holds back under 1% (war) and
  8% (spread), and the tick is 0.6 ms higher, nearly all in choosing, which costs more than it saves
  while most of a world still goes.

## What sending places apart saves

These compare the bench of a crowd
([What a crowd costs and how it looks](benchmarking.md#what-a-crowd-costs-and-how-it-looks)) before and after
[decision 66](decisions/0066-a-units-place-goes-apart-and-a-world-is-its-changes-alone.md), on an Apple M4 Pro that
other jobs shared, in December 2026.

| Crowd | Link | Each client a second | Datagrams a world | The choosing a tick | Speed off | Place off, p99 | Delay |
|---|---|---|---|---|---|---|---|
| 106 | even, 1 ms | 50.1 → 17.8 KB | 3.41 → 1.00 | 0.80 → 0.28 ms | 0.04 → 0.01% | 0.6 → 0.6 cm | 104 → 72 ms |
| 106 | 50 ms round trip | 54.6 → 17.9 KB | 3.98 → 1.00 | 0.91 → 0.28 ms | 0.05 → 0.01% | 0.6 → 0.6 cm | 135 → 95 ms |
| 106 | and 2% loss | 54.7 → 17.9 KB | 3.98 → 1.00 | 0.93 → 0.29 ms | 0.09 → 0.04% | 0.6 → 0.7 cm | 135 → 96 ms |
| 106 | and 5% loss | 54.7 → 18.0 KB | 3.98 → 1.00 | 0.91 → 0.29 ms | 0.14 → 0.10% | 0.7 → 0.7 cm | 135 → 137 ms |
| 106 | and 5% loss, 50 ms of jitter | 54.8 → 18.1 KB | 3.99 → 1.00 | 0.97 → 0.29 ms | 0.33 → 0.16% | 1.4 → 0.7 cm | 135 → 157 ms |
| 500 | even, 1 ms | 76.4 → 57.0 KB | 5.52 → 3.00 | 13.1 → 6.7 ms | 31.7 → 0.07% | 262 → 0.8 cm | 102 → 67 ms |
| 500 | 50 ms round trip | 76.9 → 57.1 KB | 5.63 → 3.00 | 12.8 → 6.7 ms | 33.8 → 0.09% | 295 → 0.8 cm | 135 → 95 ms |
| 500 | and 2% loss | 76.9 → 57.1 KB | 5.63 → 3.00 | 13.1 → 6.7 ms | 34.1 → 0.13% | 299 → 1.0 cm | 135 → 95 ms |
| 500 | and 5% loss | 76.9 → 57.2 KB | 5.63 → 3.00 | 12.9 → 6.8 ms | 34.5 → 0.19% | 300 → 1.2 cm | 135 → 95 ms |
| 500 | and 5% loss, 50 ms of jitter | 76.8 → 57.3 KB | 5.63 → 3.00 | 13.0 → 6.8 ms | 36.6 → 0.28% | 315 → 1.6 cm | 135 → 122 ms |

- At 106 the budget holds back none after the change, where it held back 47 units a world on the even
  link and 82 with a round trip of 50 ms.
- At 500, 102 units a world still wait their turn, and 314 go as places. Over 15 seconds, with more of them in
  fights, the speeds are off for 0.18% on the even link and 0.61% on the worst.
- With all 1,200 bots within the field, which is past what a tick has time for, the choosing goes from
  71 to 53 ms, the datagrams of a world from 7.9 to 4 and the speeds off from 77 to 8%.
- The bench leaves out sending. Tracy had that at 16 ms of a 60 ms tick with 1,200 bots, over three or
  four datagrams a world ([What the budget saves](#what-the-budget-saves)), and it goes with their number.

## What choosing in arrays saves

These compare version 0.118.80 with the change after it, in which the comparison of each client with the units near it
goes over arrays ([A million pairs a tick](networking.md#a-million-pairs-a-tick)). Both are from
`nanommo_network_bench data crowds` on an Apple M4 Pro. What goes to the clients is the same, up to the
choice between units of equal priority.

| Players within 70 m | The choosing a tick | The tick, mean | The tick, p99 |
|---|---|---|---|
| 200 | 0.74 → 0.37 ms | 1.18 → 0.80 ms | 2.0 → 1.5 ms |
| 400 | 4.50 → 1.72 ms | 5.53 → 2.70 ms | 7.0 → 3.7 ms |
| 1,000 | 30.1 → 10.5 ms | 33.3 → 13.4 ms | 39.1 → 15.2 ms |

With connections, the players are spread over the land and see fewer of the others. `tools/bench/load.sh 100 10` had
these for both, in Docker on the same machine.

| Players | The delta a tick | The tick, mean |
|---|---|---|
| 200 | 1.9 → 1.2 ms | 6.8 → 7.2 ms |
| 400 | 4.3 → 2.5 ms | 13.4 → 12.8 ms |
| 600 | 7.7 → 4.5 ms | 21.6 → 20.2 ms |
| 800 | 11.8 → 7.0 ms | 31.0 → 27.7 ms |
| 1,000 | 17.5 → 9.6 ms | 42.5 → 37.3 ms |

On a vCPU of an AMD EPYC 9J14 beside the live game, built by GCC 15, the tick at 1,000 players within 70 m went from
66.7 to 34.9 ms and the choosing from 58.9 to 26.4 ms.

## What Campus Martius's field costs

Episodes 104 and 105 measured Campus Martius on the same Mac, bots local, each build on a fresh
stack, with `load.sh 100 3 campus` (a third of the bots per faction, marching in from Ember). The
first number is episode 103's game with episode 104's metrics, bots fighting in the middle. The
second adds episode 104's four standards with wardens and guardians and episode 105's bots, one in
two fighting a nearby rival first. Tick means cover the last 25 seconds of each step.

| Bots in Campus Martius | Ticks a second | The tick (mean) | The tick (p50) | The field a tick | Each client's world a second | Held back | Kills a minute | Standards taken a minute |
|---|---|---|---|---|---|---|---|---|
| 100 | 20 → 20 | 3.76 → 4.01 ms | 3.8 → 4.0 ms | none → 17 µs | 27 → 29 KB | 1.4% → 1.4% | 120 → 87 | none → 0 |
| 200 | 20 → 20 | 6.29 → 7.05 ms | 7.0 → 7.4 ms | none → 37 µs | 50 → 61 KB | 6.2% → 21.6% | 240 → 98 | none → 2.7 |
| 300 | 20 → 20 | 10.56 → 11.04 ms | 13.4 → 14.1 ms | none → 49 µs | 63 → 66 KB | 20.7% → 32.6% | 313 → 134 | none → 2.7 |

- The field (four bosses thinking, blows on them, standard holders) takes 49 µs a tick at 300 bots,
  under half a percent, growing with players near the bosses, as a boss scans the cell it is in and the
  eight round it.
- The tick is 0.5 ms higher at 300 and 0.8 ms at 200, with four crowds at the standards in place of
  one in the middle, which puts more players in each view, enlarges client worlds and, from 200
  bots, raises what the budget holds back. 20 ticks a second hold at each step, and the p99 stays in
  the same histogram buckets, up to 10 ms at 200 and 20 at 300.
- Seven standards changed hands in the after's three steps, four from wardens and three from a
  guardian, covering the whole standard life. Kills fell by over half at 200 and 300 and over a
  quarter at 100, as half the bots fight the bosses.

Episode 106 measured it again the same way, from episode 105's game to the towers by the bases, the
score, and bots that storm the nearest rival tower once their faction holds two standards.

| Bots in Campus Martius | Ticks a second | The tick (mean) | The tick (p50) | The field a tick | Each client's world a second | Held back | Kills a minute | Towers taken a minute |
|---|---|---|---|---|---|---|---|---|
| 100 | 20 → 20 | 3.63 → 4.09 ms | 3.6 → 4.2 ms | 18 → 17 µs | 31 → 34 KB | 1.5% → 1.5% | 85 → 70 | none → 0 |
| 200 | 20 → 20 | 6.50 → 7.32 ms | 7.2 → 7.5 ms | 33 → 31 µs | 61 → 64 KB | 18.4% → 18.8% | 123 → 123 | none → 0 |
| 300 | 20 → 20 | 11.31 → 11.39 ms | 14.6 → 14.7 ms | 50 → 37 µs | 66 → 69 KB | 31.3% → 26.5% | 216 → 232 | none → 2.6 |

- The nine towers and their mending add little. At 300 bots the field takes 37 µs against 50,
  because some bots were at the towers instead of near the bosses.
- The tick is 0.1 ms higher at 300 and 0.8 ms at 200, at 20 ticks a second throughout. Client worlds
  grow a little with nine more units in view. The budget held back about as much at 200 and less at
  300, which follows where crowds form in a three-minute run.
- Three towers fell in the after's steps, two to Victoria and one to Concordia, once a faction held
  two standards. Five standards changed hands before, four after.

## Drops on the ground

A program outside the repo put 500 [drops](networking.md#drops), which is the most a land holds, among
players on the island and timed 300 steps of the world with the messages about drops to all players. In
the second half of the run one drop falls and one player picks up all in reach in each tick. The numbers
are medians in one process on an Apple M4 Pro beside other work, without sockets.

| Players | Step, without drops → with 500 | News of a tick where all lie still | News of a tick with a fall and a pick-up | `PickUpAll` | First list per client | Then per client a second |
|---|---|---|---|---|---|---|
| 100 within 20 m | 29.5 → 32.2 µs | 0.7 µs | 11 µs | 8.9 µs | 11.7 KB | 684 B |
| 100 within 120 m | 25.3 → 27.3 µs | 0.6 µs | 6 µs | 1.3 µs | 5.0 KB | 314 B |
| 400 within 20 m | 120 → 123 µs | 2.9 µs | 44 µs | 8.3 µs | 12.1 KB | 700 B |
| 400 within 120 m | 98 → 102 µs | 2.9 µs | 27 µs | 1.4 µs | 5.0 KB | 319 B |

- The 500 drops add 2 to 3 µs to a step, which looks through them for those whose time is up.
- Clients are told what changed, and a tick without a change costs a look at the cell of each player.
- The first list is what a player gets on joining or coming back from another land, once, over TLS.

The client was measured on the same Mac at 2560×1440 in the Woodblock print, with drops of all kinds
spread over the 23 m before the camera and the same frame drawn with and without them in turns. The
numbers are medians, and other jobs on the computer make the same frame vary by 1 ms between runs.

| Drops in view | Place | GPU | CPU | Draws |
|---|---|---|---|---|
| 50 | Tall grass | 9.9 → 10.6 ms | 4.0 → 4.2 ms | 127 → 189 |
| 200 | Tall grass | 9.2 → 12.1 ms | 3.8 → 4.5 ms | 127 → 381 |
| 200 | Cobbles in the town | 10.9 → 12.0 ms | 4.5 → 5.3 ms | 71 → 325 |

- A drop costs the GPU about 14 µs, a third of which goes to the pixels. The rest goes to the triangles, 700 for
  a sword and 1,140 for three bones. The grass that it presses and the glint cost less than the runs
  vary by.
- `LyingDrops::Update` takes 4 µs a frame for the 200.
- Shadows of drops reached 16 m at first, where 200 drops took 12.8 ms of the GPU.

## Saving positions once a second

Players walk most of the time, and the server saved each player who had moved after each tick. A change of the
place alone now goes to Redis once in 20 ticks per player, with the turns spread over the ticks
([Saving players](saving.md)). Both servers ran with 100 bots for 60 seconds, two runs each in turns, on an Apple
M4 Pro with Redis 8 in Docker and a video stream on the same machine.

| In a run | Before | After |
|---|---|---|
| Saving, mean of a tick | 3.2 and 2.9 ms | 1.5 and 2.1 ms |
| The tick, mean | 10.1 and 9.4 ms | 8.1 and 9.0 ms |
| Commands to Redis a second | 2,905 and 2,947 | 449 and 455 |
| Sent to Redis a second | 498 and 510 KiB | 49 and 50 KiB |
| Redis, share of a core | 2.8% and 2.8% | 1.1% and 1.3% |

## Redundant OpenGL calls

Most uniforms of a frame repeat the value that the shader has already, such as the light, the fog and the shadow
map. Three changes leave the repeats out, and the picture stays the same to the pixel.

- `MeshPass` (`client/render/mesh_pass.h`) binds the shader and the textures of a material once for the meshes of a
  land that share it.
- `Program` (`client/render/program.h`) owns a shader and looks up the name of a uniform once.
- `Uniforms` (`client/render/uniforms.h`) remembers the last value of a name and skips a call that would repeat it,
  with the `glUseProgram` in front of it.

These are the calls in one frame of the town at 1280×720 with three players, on an Apple M4 Pro.

| | Before | After |
|---|---|---|
| Uniforms | 1,829 | 349 |
| `glUseProgram` | 1,562 | 585 |
| `glGetUniformLocation` | 1,060 | 34 |
| Binding of textures | 629 | 218 |
| Instructions of the processor | 30.6 million | 28.1 million |

- The instructions are the difference between runs of 700 and 100 frames in `/usr/bin/time -l`, divided by 600. Two
  rounds agree within 0.2%.
- The time of a frame moved by less than it varies between runs, with a video stream on the same machine.
- A browser checks each call before the driver gets it. Chromium takes 195 ns for `getUniformLocation`, and
  `Uniforms` finds a name that it remembers in 70 ns.

## Loading a land in a browser

A browser builds a land on one thread, and the page stands still meanwhile. In Chromium at 960×540 on an Apple
M4 Pro that took 4.3 s for the Meadows on the morning of January 1, 2027, and 2.7 s in the afternoon. CPU profiles of
a client linked with `--profiling-funcs`, which keeps the names of the functions, showed where the time went.

| Part | Before | After | Change |
|---|---|---|---|
| Dressing the characters | 855 ms | 376 ms | `CornerCache` keeps the shape of a head at a corner for the triangles that meet there |
| Hair of the characters in view | 386 ms | 78 ms | The same |
| The grid that monsters find their ways over | 720 ms | 234 ms | `BoxGrid` lists the buildings by squares of 8 m, and a step asks those of the square it is in |
| Light of the lamps on the town | 854 ms | 679 ms | The grid of the town's solids has a bit per cube, in blocks of 64 |
| Plants | 336 ms | 185 ms | `Terrain::HasGroundIn` passes over the air between the floating islands |
| Normals of large meshes | 383 ms | 260 ms | A corner whose faces lie in one plane keeps the normal it has |
| Waiting for shaders before the first picture, on a first visit | 1,941 ms | 492 ms | `PendingShader` asks for a result at the first use, and the shaders compile side by side |
| The same on later visits | 161 ms | 41 ms | The same |
| Clothes before the first picture | 459 ms | 0 ms | A garment is built when a character of that build first wears it |
| The frame that builds the land, on a first visit | 4,740 ms | 2,960 ms | `Renderer::DrawAhead` has the GPU process finish the shared shaders while the page works |

- The first picture, which is the loading screen, comes 0.9 s after the page opens on a first visit, where it took
  2.7 s that morning. On later visits it comes after 0.5 s, and took 1.5 s before.
- A player saw the town later than it was built, since the loading screen took the frame that builds a land for 1/30 s
  of the 2.1 s that it stays up at least. It counts such a frame in full, which shows the town after 5.5 s in place of
  6.9 s on a first visit, and after 3.7 s in place of 5.5 s later. That includes the hairstyles and the creatures of the
  Meadows, 0.5 s of work that took a refresh of the display for each one before.
- The WebAssembly heap has 430 MB after the Meadows are built, and had 718. Clothes that nobody wore took 102 MB of
  the difference. Most of the rest was the town, whose houses were in RAM twice while the land was put together
  ([Memory](web.md#memory)).
- A native client does the light of the lamps and the normals on up to eight threads, where these changes save less.
  The server makes the grid of ways too. The five lands take 0.65 s in place of 1.19 s.
- A first visit was imitated by a change to the text of each shader, since macOS keeps the compiled form of those it
  knows between runs of a browser.
- The first draws of a first visit take 1.8 s of the GPU process, where the driver finishes the shaders. 1.2 s of it now
  pass while the page makes the world and the town. Drawing ahead with the shaders of the plants and the sea gained
  nothing, as the meshes that the page uploads at that point wait for the GPU process. A new set of vertex attributes
  costs about 10 ms for a shader that is finished otherwise, and the first frame of the Meadows has 20 of them.
