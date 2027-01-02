# Worlds and lands

A world is a game server, `nanommo_server`, with players, monsters and lands. Worlds register
with [Consul](https://developer.hashicorp.com/consul), HashiCorp's service registry, and the login
server asks Consul for the worlds that are up, which lets a new world start without changes to the
client, the login server or Prometheus. Compose runs Ember on port 7777 and Frost on 7787, on an
island from another seed, with each world's Campus Martius two ports above, on 7779 and 7789 (see
[Campus Martius](#campus-martius)). Consul's UI is at http://localhost:8500.

A world takes the port as the first argument (7777 by default), and the rest from these settings.

| Setting | Default | What it is |
|---|---|---|
| `NANOMMO_WORLD` | `Ember` | The name, up to 16 letters and digits |
| `NANOMMO_WORLD_SEED` | `1` | The seed that the lands' islands grow from |
| `NANOMMO_PUBLIC_HOST` | `localhost` | Where players reach it, on the port of the world; Compose takes it from your shell |
| `NANOMMO_METRICS_PORT` | `9464` | Where Prometheus reaches the metrics, which a second world on the machine needs another of |
| `NANOMMO_CONSUL_HOST` | `127.0.0.1` | Where Consul is, on port 8500 |
| `NANOMMO_CONTENT` | `data` | The content folder, in the repository it was built from, or `content` beside the programs in a download (see [Content](content.md)); the image has a copy |
| `NANOMMO_CAMPUS` | none | `1` makes it the Campus Martius of the world, which runs the battle land alone |
| `NANOMMO_JOINED` | none | `1` joins Candlemere, the Meadows and the Ashlands, which players can then walk between (see [Joined lands](#joined-lands)). Compose takes it from your shell |
| `NANOMMO_GAME_MASTERS` | none | The characters whose game masters' commands the server takes, such as `/tp`, `/invisible` and `/battle`, by name, with commas between them (see [Game masters](game-masters.md)) |
| `NANOMMO_LIVE_PARTY` | none | The character whose party all players join as they log in, for a stream, which game masters other than that character stay out of (see [Parties](parties.md)) |

- A world registers the name, address, public host and port, metrics port, player count and start
  time, with a health check that turns critical ten seconds after the last pass.
- The tick loop sends a heartbeat each two seconds, and a separate thread takes it to Consul, which
  keeps a slow Consul from holding up a tick. A heartbeat that finds the last one still waiting
  skips. Heartbeats pass the check, which drops a world that stops ticking from the list until it
  ticks again.
- A world registers again when the player count changes, as re-registering keeps the check's status,
  and after an error, as Consul forgets the worlds on restart. Consul forgets a world that stays
  critical for a minute.
- The registered address is the one the kernel sends to Consul from, which Consul and Prometheus
  reach inside Compose's network. Players reach the public host, which in Docker is the machine the
  ports are published on.
- A stopping world deregisters and leaves the list at once.
- A world's name is the ID in the `players` table, and two worlds with one name share their players.
  In Consul each instance registers under name and port, such as `Ember-7777`, as a world can run as
  two instances on two ports for a moment. The login server lists each world once, at the newest
  instance, and Prometheus labels each instance with the `world` in the registration.
- Playing from another machine needs the worlds started with this machine's address, which the
  servers' certificate has to name too. Run `scripts/certificates.sh tls 192.168.1.20`, then
  `NANOMMO_PUBLIC_HOST=192.168.1.20 docker compose up -d` (see
  [Getting started](getting-started.md#6-play-from-another-computer)).
- Consul runs in development mode as one server with the state in memory. Worlds register again
  within two seconds, which makes a restart's loss brief. Production would run three or five Consul
  servers to survive a failure.

This runs a third world without editing a file.

```bash
docker compose run -d --name gale -p 7797:7797 -p 7797:7797/udp \
  -e NANOMMO_WORLD=Gale -e NANOMMO_WORLD_SEED=3 server 7797
docker stop gale && docker rm gale
```

Worlds keep separate players, with a `players` row per character in the world and Redis hashes
`player:<world>:<character id>`. The migration that added the `world` column defaults it to Ember, which
keeps players from before worlds in Ember and lets older servers keep saving during a deploy's
migration, and the saver writes a player left unsaved from before worlds to Ember. The website
rankings show each player's world. The bots connect to port 7777 of their host and play in Ember
(`server` in Compose).

## The world's library

A world's rules are the library `nanommo_world`, which needs no database or network. It has `World`,
with the players, monsters and NPCs and their levels, trades (`server/world/trades.h`), duels
(`server/world/duels.h`), guild wars (`server/world/wars.h`), where players have been (`server/world/history.h`), who is
near whom (`server/world/cells.h`), what each player is shown (`server/net/shown.h`) and what inputs do
(`server/world/inputs.h`). The world server links it with MySQL, Redis, Consul and the rest around it, and
other programs can run a world with the same rules, as the client does [offline](web.md#offline).

Guilds and the openings of Campus Martius go straight to MySQL and Redis, and their code is in `server/storage/`
with that of the players. The world gets from them what the rules ask for, such as the guild on a `Player`.

| In `server/net/shown.h` | |
|---|---|
| `ToProtocol` | A player, a monster or an NPC as the protocol has it |
| `YouIn` | What a player's client is told about them each tick, with the last input applied |
| `BagOf`, `QuestsOf` | Their bag and their quests, as each goes when it's changed |
| `ForPlayers` | What the players near an event see of it |

| In `server/world/inputs.h` | |
|---|---|
| `Inputs` | Each player's numbered inputs, which wait for their tick, the queue's limits, and the last one applied |
| `DoItem` | An item moved, used or thrown away |
| `DoCraft` | A recipe started, or stopped |

## Lands

Each world has the lands of the [world file](world.md), five for now, each a separate island, with the
gates between them and the biome each looks like. The server, the client and the bots read them in
the order of the file, since the server tells a client the land by the place in that order.
[The island](island.md) covers how an island grows from a seed and how the client draws it.

| Land | Seed | Look | Gates |
|---|---|---|---|
| Meadows | the world's seed | where players start | On [The Tapers](world.md#crossings), a round platform at (58, 43) outside the wall, with the Ashlands to the south, the Crypt to the west and Candlemere to the east |
| Ashlands | the world's seed + 1000 | a desert of dunes and charred trees, with lava along the shore and a red haze | 10 metres north of the middle, to the Meadows |
| Crypt | the world's seed + 2000 | a [dungeon](dungeons.md) of vaulted rooms, a maze and a cave under the ground | 8 metres south of the middle, to the Meadows |
| Candlemere | the world's seed + 4000 | a [castle](castles.md) on a crag over a lake, among firs under a pale sky | 19 metres north of the middle, at the foot of the castle's bridge, to the Meadows |
| Campus Martius | the world's seed + 3000 | trodden grass and dust, bronze light, where the factions fight | None: players come in at their faction's base, from their herald |

A world server runs the [Game Loop](https://gameprogrammingpatterns.com/game-loop.html) of Game
Programming Patterns at a fixed time step. A timer calls `Server::Tick` 20 times a second, and
`NextTick` (`server/world/tick.h`) counts a tick from when the last one was due, which has a late world
run ticks back to back until it has caught up. A world more than a second behind drops the ticks it
missed.

The world server runs the lands as copies in one tick loop, each a `World` with separate players
and monsters (`server/world/copies.h`). An open land has one copy shared by the world. A dungeon has one
per party, or per player without a party, made at the gate with separate monsters, which keeps others out.

- `Copies::For` picks the copy for a player at the gate of a dungeon. It takes the one a member of the party
  is in, else the one the player made before, else one that a member made, and makes a new copy otherwise.
  Leaving the party inside doesn't move a player out.
- A dungeon with an `open_s` closes that many seconds after the copy was made, which is 1,200 for the Crypt, also
  if players leave and come back. `Copies::Close` puts the players inside, alive or dead, in front of the gate
  outside, with a line from nobody, and the next step drops the copy. Going in again makes a new one.
- An empty dungeon copy stops, the monsters stay where they are and don't respawn, and it waits five
  minutes for the players, who find it as they left it, before it goes.
- Players in a dungeon are saved three metres out of the gate in the land it leads to, as the copy may
  be gone when they return. After a deploy it is, having run in the previous instance, which puts a
  dungeon player outside the gate in the next instance.
- An empty copy gets no broadcasts.
- The `nanommo_copies` metric counts each land's copies.
- With `NANOMMO_JOINED` the lands of the `continent` have one copy together ([Joined lands](#joined-lands)).

- Players wade into the Meadows' sea up to their knees but not into the Ashlands' lava, as each land
  sets how deep the sea can be waded and the `Terrain` takes that.
- Each land has a clearing in the middle without trees and with gentle slopes, sixteen metres out
  (`clearing` in the [world file](world.md)), or 56 in Campus Martius, with room for the bases forty
  metres out. The `Terrain` takes the radius from the land's shape, and the slopes start to rise
  four metres inside it.
- A gate is a disc in the color of the sky over the land it leads to, on two cobbled steps with four pillars, which
  carry crystals of that color. `GateCubes` (`client/scenery/gate.cc`) draws them from the shapes in
  `client/render/cube.h`. A gate on a crossing or in a dungeon has the magic over the floor that's there
  (`HasPillars` in `common/content/crossing.h`). The content checks that each gate has a twin and each dungeon a
  gate.
- A player goes through a gate on request, which is `Input`'s `through` with the place of the land behind it
  in the world file. `Copies::GoThrough` checks that a gate of the player's land leads there, that the
  player stands on the gate's storey within 3.5 m of the middle (`kPassageReach` and `kPassageLead` in
  `common/terrain/lands.h`), and that the player is alive. Then it moves the player, who comes out three
  metres past the middle of the twin gate, facing the way that the gate gives, the center of a crossing or the same
  way as before. A request that fails is refused with the reason in the chat, and walking over a gate leaves a player
  where they are.
- The client offers a gate within 2.5 m with a line over the hotbar (`Threshold` in `client/ui/threshold.h`), which
  the F key, a click on the line or a click on the magic above the gate accepts. Loot in reach takes the key and
  the place of the line first, and both are drawn by `DrawKeyPrompt` (`client/ui/key_prompt.h`). A click on the magic from up to
  14 m away, or on a gate on the map, walks there and goes through on arrival, unless the walk is broken off.
  The magic takes the figure in for 0.6 s before the request goes out, and a refusal within a second gives it
  back.
- The server sends each client the land it is in and the land's seed, and the client rebuilds the land in the
  look of the biome when the seed changes. Making the island and the chunks again takes
  a moment, which the client spends behind a loading screen (see
  [The loading screen](interface.md#the-loading-screen)).
- The `players` table and the Redis hashes keep the player's land by name, which brings them back
  where they left. The migration defaults the column to the Meadows, where earlier players were, which
  also lets older servers keep saving during a deploy's migration.
- The players-online metric has a `land` label, and the dashboard shows each world's lands apart.
- The bots go through one of their land's gates on one trip in five, which spreads them over the lands,
  and each that enters the Crypt without a party gets a separate copy. A bot that follows a player who is
  gone at a gate goes through it as well, into a dungeon if both are in one party (`GateTaken` in
  `tools/bot/follow.h`) and it's one of the nine that do (`kMostDelvers`).

With the copies in one process, a trip through a gate is a move from one `World` to another within a
tick. A server per land would let each land have a separate machine, and a trip would hand the player
over between servers with a save and a token, like a login. Campus Martius is the one land run that
way, as it is open for half an hour a day and shouldn't slow the rest of the world (see below).

## Joined lands

A server with `NANOMMO_JOINED=1` runs the lands of the [`continent`](world.md#the-continent) in one `World`,
on the ground that [One world for joined lands](island.md#one-world-for-joined-lands) describes. The Crypt and
Campus Martius stay as they are. The setting is off by default, and worlds without it have their lands behind
gates as before.

```bash
docker compose run -d --name gale -p 7797:7797 -p 7797:7797/udp \
  -e NANOMMO_WORLD=Gale -e NANOMMO_JOINED=1 server 7797
```

`NANOMMO_JOINED=1 docker compose up -d` joins the lands of Ember and Frost.

- `UseWorld` makes two tables of `Lands()` and `Gates()` from the world file, one with the lands apart and one
  with them joined, and `JoinLands` picks the one that the process goes by. In the joined one a `Land` has the
  `middle` of the tile and the gates have their places in the world. A gate between two joined lands is a
  quick way from one to the other within the same `World`.
- Such a gate opens for a character once they've been to the land behind it on foot or by air (`Opens` in
  `common/terrain/lands.h`). `World::Settle` gives them a flag such as `reached_Ashlands`, which is saved with
  those of their quests and sent in `Quests.flags`, and `Copies::GoThrough` refuses the gate without it. The
  knot over a closed gate is small and calm. Characters with experience and without such a flag are from
  before the lands were joined and get the flags of all of them as they log in.

  ![The Tapers for a new character, with the small knot of the closed gate to the Ashlands on the left and the open one to the Crypt on the right](screens/closed-gate.webp)

- The server says so in `World.joined`, field 47, with which the client and the bots pick the same table.
  Places in the protocol are then from the center of the world, which is the middle of the Meadows.
- `World.land` and `World.seed` are those of the tile that the player is on. The minimap, the name of the
  land, the weather, the hourly events, the metrics by land and the place where the dead come back go by it.
- Saves, the events for ClickHouse, the chat's marks and `/tp` keep a land and a place from the middle of that land.
  `InWorld` and `InLand` (`common/terrain/lands.h`) convert them by the middle of the tile, which is exact in
  the whole millimeters of a save. A player can go back and forth between a server with the setting and one
  without it and wakes up on the same spot.
- The client builds the ground of all joined tiles as the player arrives and predicts over the seams with it.
  On computers it uploads and draws all of them, and builds the bodies of their creatures. The loading screen covers
  this and gets a frame between two lands (`App::DrawNeighbor`). As the player crosses a seam on foot or by
  air, `App::Cross` takes over the new land for the HUD, the map and the player's rules without a loading screen. A gate
  still hides the jump behind one.
- Browsers and phones have the memory for one land and draw the tile that the player is on. They load the next one
  behind the loading screen as the player crosses a seam, while the server walks them on.
- The maps have a sheet for each tile ([The map and the minimap](interface.md#the-map-and-the-minimap)).
- The [crystals and plants to harvest](crafting.md#harvesting) have ids over all lands and are harvested over a
  seam too.
- `NANOMMO_JOINED=1 ./build/bin/nanommo_client --offline` has the joined lands without a server.
- The bots walk to the middle of a neighboring land on one trip in five (`NextLand` in `tools/bot/wander.h`)
  and take a gate on one in five of the others. The gates between joined lands are left out (`RandomGate`), since
  a road leads there.

`lands_test.cc` checks both tables, and `joined_copies_test.cc` has a joined world with the monsters, gates and saves.

## Campus Martius

Each world's Campus Martius is another instance of it, the same `nanommo_server` with the world's name
and seed, on a port two above the world's and with `NANOMMO_CAMPUS=1`, which makes it run the battle
land alone (`Copies`' `battle`) while the world's instances run the other lands. The players there are
the world's characters, with their rows, Redis hashes and leases, as a deploy's next instance has
them. A player goes there and back as a handover moves them (`HeldPlayers::Move`), and the instance they
leave saves them, issues a token, passes the lease on and sends a `Move`, which the client follows
behind the loading screen.

- It is open in the hours from `data/campus.txtpb`, daily at 19:00 UTC with 30 minutes of lobbies
  and then 30 of fighting, and when an admin or game master opens it until a time held in Redis's
  `campus:<world>`, which Redis drops as the call ends (`server/storage/battles.h`, `scripts/campus.sh`,
  `/battle` in the chat). The value is the closing second, or the closing second and the second the
  fight starts, separated by a space, for a call with lobbies. It works out which once a second in
  the tick (`OpeningAt`, in `common/content/campus.h`) and logs changes as "Campus Martius is open
  until 20:00 UTC" and "Campus Martius has closed". The clock is the servers', in UTC.
- An opening with lobbies starts the field in the lobby phase (`Phase::kLobby`), in which a player
  arriving goes to a copy of the battle land for their faction (`Copies::Lobby`), which holds the
  faction's room at the middle (`World::Build`) and none of the field. As the fight starts,
  `CampusMartius::StartFight` moves all lobby players to the field copy at their faction's base
  (`Copies::Muster`), which leaves the lobby copies empty, and logs "Campus Martius's fight has
  started, with 12 players". Until then, the clients' board gets the players waiting by faction
  (`Copies::Waiting`) with the battle's other numbers.
- It registers with Consul as an instance of the world, `Ember-7779`, with Meta `campus` set to `1`,
  `closes` holding the closing time in seconds since the epoch, or 0 while closed, and `fights`
  holding the second the fight starts, or 0 without lobbies, and registers again as either
  changes. `Consul::Worlds` leaves it out, which keeps the login server listing the world
  at the newest instance and keeps a stopping world handing the players over to that. The world's
  instances find it by world name with `Consul::Campus`, each two seconds on the heartbeat thread. The
  gateway lets a page reach it, as it does other instances.
- A world sends a sworn player there when they ask their faction's herald, while Consul has it open
  with over a minute left, and with lobbies, while over a minute of them is left (see
  [Campus Martius](factions.md#campus-martius)). It takes players sworn to a
  faction with a base, placing them at that base, and turns others away with their lease released.
- It saves the players by their herald, as a dungeon's are saved outside it, which keeps Campus Martius
  out of Redis and MySQL and logs a player who logs out there back into their world. A world that finds
  a player saved in a land it doesn't run, which shouldn't happen, puts them in the middle of the
  Meadows.
- The players there share the world chat, their guild's chat and whispers with the players in the other lands
  ([Between instances](chat.md#between-instances)).
- Each second while closed, it sends everyone there, including those arriving as it closes, back to
  the world's newest instance as Consul has it, and without one closes their sessions, which saves
  them by their herald.
- Stopping it, as a deploy does, hands the players to the world's newest instance and ends their
  battle. A deploy of the world leaves Campus Martius alone, and the players there return to whichever
  instance is newest when it closes.
- A crash loses what an instance crash loses elsewhere. Leases run out in ten seconds, Redis has the
  players by their herald from the last tick, and the kills, kept in memory, are lost.

#### The field

The battle land's world has the field, `Field` in `server/world/field.h`, the one land with one. The
standards' bosses and towers are entities in an EnTT registry, made of components. Units split this
way follow the [Component](https://gameprogrammingpatterns.com/component.html) pattern of Game
Programming Patterns, in the form of an entity component system, which the chapter mentions as a step
further. An entity is an id, the components are plain data, and the code that runs over them is in
`World`.

| Component | On | Holds |
|---|---|---|
| `Monster` | Bosses | The `Monster` that the kind makes, the world's boss |
| `Holds` | Bosses | The standard it holds |
| `Side` | Bosses, towers | The faction it fights for, none for a warden, a faction for a guardian or tower |
| `Contest` | Bosses, towers | What each faction's blows have taken from it |
| `Unit` | Bosses | The id clients know it by, from the same count as the world's monster ids |
| `Tower` | Towers | Kind, place and health |
| `Razed` | Towers | Marks a fallen tower, which stays down |

- Each tick, after the players' blows, `Settle` gives a standard whose boss fell to the faction that
  took the most from it and raises the next boss once the fallen one has lain five seconds. Bosses then
  think as the world's bosses do, each tick, through the monsters' `Act`, among the players their side
  fights.
- Towers don't think. `Raze` gives a fallen tower to the faction that took the most from it and marks
  it `Razed`, and `Mend` makes a tower whole a minute after the last blow.
- The field keeps each faction's score from kills, standards and towers taken.
- Each opening restarts the field from the campus file, with a warden at each standard, none held, all
  towers standing and zero scores, and a deploy or crash loses it all, as it does the kills.
- EnTT is fetched at version 4.0.0, pinned by hash, and the world's rules use it header-only, which
  carries it into the browser build too.

#### Decisions

Why Campus Martius is an instance of the world, on a separate server, open on a schedule, is
[decision 48](decisions/0048-campus-martius-is-its-worlds-instance-with-one-land-open-on-a-schedule.md).
Why players go by their herald with a `Move`, are saved by them, and are sent home at the close is
[decision 49](decisions/0049-players-go-to-campus-martius-by-their-herald-are-saved-by-them-and-sent-home-as-it-closes.md).
Why the standards' bosses are EnTT entities with the monsters' ids is
[decision 53](decisions/0053-campus-martiuss-standards-bosses-are-entt-entities-with-the-monsters-ids.md).

## Walking by yourself

A double click on the ground or a click on the map sends `Input.walk_to`, and the world finds a way
around obstacles and walks the player along it, a step per tick, at a run. Movement keys, a swing, a
skill, dying or changing land cancel the walk.

- `Paths` (`common/terrain/paths.h`) divides a land into squares of 1 m. A square is open if the nine points on it,
  half a meter apart, can be walked on, which keeps a path clear of trunks and walls. The copies of a land share
  the squares, which are made once.
- About 6% of the walkable places in the middle 240 m of the Meadows lie in gaps too narrow for an open square, such as
  the ground beside a lamp post, a wall or a tree. A path into a gap ends with steps of half a meter from a close open
  square, and one out of a gap starts with them. Where a straight walk in or out is free, it takes that.

```
   . . . . . .      F from, T to
   . F o . . .      o open square of the path
   . . . o x x      x closed square, # the post in it
   . . . . i x      i half-meter steps over closed squares (Paths::OutOf)
   . . . . T #
```

- An unobstructed walk goes straight without a search. Otherwise A*, a form of
  [Dijkstra's algorithm](https://algs4.cs.princeton.edu/44sp/), finds the shortest way over the
  squares, with a [priority queue](https://algs4.cs.princeton.edu/24pq/) ordered by cost so far plus
  the octile distance left, as far diagonally as possible and then straight. Squares have eight
  neighbors, and the way doesn't cut the corner between two squares that touch at it.
- The search goes on from the square $n$ with the lowest $f(n)$. The cost so far $g(n)$ adds up the steps, each at the
  length of 1 or $\sqrt{2}$ m, three times that in water a swimmer crosses (`kSwimCost`) and eight times on
  [corrupted ground](gameplay.md#corrupted-ground) (`kShunned`). The estimate $h(n)$ comes from the meters $\Delta x$ and $\Delta z$ to
  the goal.

$$
f(n) = g(n) + h(n) \qquad h(n) = \max(\Delta x, \Delta z) + (\sqrt{2} - 1) \min(\Delta x, \Delta z)
$$

- No way over the squares costs less than $h(n)$, since a step costs at least the length. The first way that no waiting
  square can beat is therefore a cheapest one over the squares.
- A search visits 40,000 squares at most, then goes as near as it got. On Ember's Meadows a search from
  the middle to a point on the island takes about a quarter of a millisecond, the slowest about two and
  a half, against a 50 ms tick.
- A way between [joined lands](island.md#one-world-for-joined-lands) goes in legs along the roads over the
  necks, with a search each.
- The way is straightened to the turning points by going from the current square to the farthest
  square still in sight, and again from there.
- Square costs and predecessors persist between searches and count while stamped with the current
  search number, which spares a search clearing or allocating memory.
