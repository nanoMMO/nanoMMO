# Worlds and lands

A world is a game server, `nanommo_server`, with players, monsters and lands of its own. Each one
registers with [Consul](https://developer.hashicorp.com/consul), HashiCorp's service registry, and
the login server asks Consul for the worlds that are up, so a new world needs no change to the
client, the login server or Prometheus. Compose runs two, Ember on port 7777, and Frost on 7787,
on an island from another seed, with each world's Campus Martius two ports above it, on 7779 and
7789 (see [Campus Martius](#campus-martius)). Consul's UI is at http://localhost:8500.

A world takes its port as its first argument (7777 by default), and the rest from these settings.

| Setting | Default | What it is |
|---|---|---|
| `NANOMMO_WORLD` | `Ember` | Its name, up to 16 letters and digits |
| `NANOMMO_WORLD_SEED` | `1` | The seed its lands' islands grow from |
| `NANOMMO_PUBLIC_HOST` | `localhost` | Where players reach it, on its port; Compose takes it from your shell |
| `NANOMMO_METRICS_PORT` | `9464` | Where Prometheus reaches its metrics, which a second world on the machine needs another of |
| `NANOMMO_CONSUL_HOST` | `127.0.0.1` | Where Consul is, on port 8500 |
| `NANOMMO_CONTENT` | `common/content` | The content folder, in the repository it was built from, or `content` beside the programs in a download (see [Content](content.md)); the image has its own |
| `NANOMMO_CAMPUS` | none | `1` makes it its world's Campus Martius, which runs the battle land alone |
| `NANOMMO_GAME_MASTERS` | none | The characters whose game masters' commands the server takes, such as `/tp`, `/invisible` and `/battle`, by name, with commas between them (see [Game masters](gameplay.md#game-masters)) |

- A world registers with its name, its address, the public host and port, the metrics port, how
  many players it has and when it started, and a health check that turns critical ten seconds
  after its last pass.
- Every two seconds, the tick loop sends a heartbeat, and a thread of its own takes it to Consul, so
  a slow Consul can't hold up a tick, and a heartbeat that finds the last one still waiting skips.
  Each heartbeat passes the world's check, so a world that stops ticking drops out of the list, and
  comes back when it ticks again. A world registers again when its players change, as registering
  again keeps the check's status, and after an error, as Consul forgets its worlds when it restarts.
  Consul forgets a world that stays critical for a minute.
- A world registers the address the kernel sends to Consul from, which is the address Consul and
  Prometheus reach it at, inside Compose's network. Players reach it at its public host instead,
  which in Docker is the machine the ports are published on.
- When it stops, a world deregisters, and leaves the list at once.
- A world's name is its ID in the `players` table, so two worlds with one name share their players.
  In Consul, each instance of a world registers under its name and port, such as `Ember-7777`, as a
  world can run as two instances for a moment, on two ports. The login server lists each world
  once, at its newest instance, and Prometheus labels each instance with its world, from the
  `world` in its registration.
- To play from another machine, start the worlds with the address of this one, which the servers'
  certificate has to name too. Run `scripts/certificates.sh tls 192.168.1.20`, then
  `NANOMMO_PUBLIC_HOST=192.168.1.20 docker compose up -d` (see
  [Getting started](getting-started.md#6-play-from-another-computer)).
- Consul runs in development mode, as one server, which keeps everything in memory. Each world
  registers again within two seconds, so a restart loses nothing for long. In production, Consul
  would run as three or five servers, so that one can fail.

This runs a third world, with nothing changed in a file.

```bash
docker compose run -d --name gale -p 7797:7797 -p 7797:7797/udp \
  -e NANOMMO_WORLD=Gale -e NANOMMO_WORLD_SEED=3 server 7797
docker stop gale && docker rm gale
```

Each world keeps its own players. The `players` table has a row per account and world, and the
players in Redis are `player:<world>:<account>`. The players from before there were worlds stay in
Ember, as the migration gives the table's `world` column Ember as its default, which also keeps the
servers from before saving while a deploy migrates, and the saver writes a player that was unsaved
before worlds to Ember. The rankings on the website show each player's world. The bots connect to
port 7777 of the host they're given, so they play in Ember (`server` in Compose).

## The world's library

A world's rules are a library of their own, `nanommo_world`, which needs no database or network.
It has `World`, with its players, monsters and NPCs, their levels, their trades (`server/trades.h`)
and duels (`server/duels.h`), their guilds' wars (`server/wars.h`), where its players have been
(`server/history.h`), who's near whom
(`server/interest.h`), what each player is shown of it (`server/shown.h`) and what their inputs do
(`server/inputs.h`). The world server links it, with MySQL, Redis, Consul and the rest around it,
and anything else that runs a world can too, with the same rules for each, as the client does,
[offline](web.md#offline).

| In `server/shown.h` | |
|---|---|
| `ToProtocol` | A player, a monster or an NPC as the protocol has it |
| `YouIn` | What a player's own client is told about them each tick, with the last input applied |
| `BagOf`, `QuestsOf` | Their bag and their quests, as each goes when it's changed |
| `ForPlayers` | What the players near an event see of it |

| In `server/inputs.h` | |
|---|---|
| `Inputs` | Each player's numbered inputs, which wait for their tick, the queue's limits, and the last one applied |
| `DoItem` | An item moved, used or thrown away |
| `DoCraft` | A recipe started, or stopped |

## Lands

Each world has four lands, each an island of its own. They are the Meadows, where players start,
the Ashlands, where ash and charred trees stand around lava, under a red haze, the Crypt, a dungeon
of grey stone around a green ooze, and Campus Martius, a field of trodden grass and dust under a
bronze light, where the factions fight. `common/terrain/lands.h` lists them for the server, the client
and the bots, in one order, as the server tells a client which land it's in by its place in the
list, and lists the gates between them. [The island](island.md) has how each island grows from its
seed, and how the client draws its ground, trees and sea.

| Land | Seed | Gates |
|---|---|---|
| Meadows | the world's seed | 10 metres north of the middle, to the Ashlands; 12 metres east, to the Crypt |
| Ashlands | the world's seed + 1000 | 10 metres north of the middle, to the Meadows |
| Crypt | the world's seed + 2000 | 10 metres north of the middle, to the Meadows |
| Campus Martius | the world's seed + 3000 | None: players come in at their faction's base, from their herald |

The world server runs its lands as copies, in its one tick loop, each a `World` with its own players
and monsters (`server/copies.h`). Each open land has one copy, which everyone in the world shares. A
dungeon has one for each player who goes in, made as they go through its gate, with its own
monsters, so that nobody else is in it.

- A dungeon's copy that has nobody in it stops. Its monsters stand where they are, and don't come
  back to life. It waits five minutes for its player, so that someone who steps out finds it as they
  left it, and then it goes.
- The players in a dungeon are saved outside it, three metres out of its gate in the land it leads
  to, as its copy may be gone by the time they're back. After a deploy it is, as it ran in the
  instance before, so a player in a dungeon comes out of it, in the next instance, where they went
  in.
- A copy that has nobody in it gets nothing broadcast.
- The `nanommo_copies` metric counts each land's copies.

- Players wade into the Meadows' sea up to their knees, and not into the Ashlands' lava, as each
  land says how deep its sea can be waded, and its `Terrain` takes that.
- Each land has a clearing in its middle, where no tree grows and the slopes are gentle, sixteen
  metres out (`Terrain::kClearing`), or in Campus Martius a field of 56, with room for the
  factions' bases forty metres out. The land says how far, and its `Terrain` takes that too, and
  the slopes start to rise four metres inside it.
- A gate is a round platform, a rim of the land's stone with a disc in the colour of the sky of the
  land it leads to set into it, in a ring of six standing stones, each on a flat base and coming to a
  point. The client draws them as cubes in the shapes `client/cube.h` has, a box, a disc and a
  spire, each made of flat-shaded triangles.
  A player who walks within a metre of its middle goes to that land, and comes out three metres past
  the middle of its twin there, the gate that leads back, the way they were facing, so that they walk
  on out of it. Each gate has a twin, and each dungeon a gate, which a `static_assert` checks.
- The server sends each client its land and its land's seed, and the client builds that land in its
  look, from `client/atmosphere.h`, whenever the seed changes. That takes a moment, as it makes the
  island and its chunks again, so the client does it behind a loading screen (see
  [The loading screen](graphics.md#the-loading-screen)).
- The `players` table and the players' hashes in Redis keep the land a player is in, by its name, so
  they come back where they left. The migration gives the column the Meadows as its default, which is
  where the players from before were, and keeps the servers from before saving while a deploy
  migrates.
- The players-online metric has a `land` label, and the dashboard shows each world's lands apart.
- The bots go into one of their land's gates on one trip in five, so they spread over the lands, and
  each that goes into the Crypt gets a copy of its own.

Running a world's copies in one process makes a trip through a gate a move from one `World` to
another, within a tick. With a server for each land, each land could have a machine of its own, and
a trip would hand the player over from one server to the other, with a save and a token, like a
login. Campus Martius is the one land that does, as it's open for half an hour a day, and what
happens there shouldn't slow the rest of the world (see below).

## Campus Martius

Each world's Campus Martius is another instance of it, running the same `nanommo_server` with the
world's name and seed, on a port two above the world's, and `NANOMMO_CAMPUS=1`, which makes it run the
battle land alone (`Copies`' `battle`), as the world's own instances run every other land. Its
players are the world's characters, with their rows, Redis hashes and leases, as a deploy's next
instance's are, so a player goes there, and back, as a handover moves them (`Server::Move`), and the
instance they leave saves them, issues each a token, passes their lease on, and sends a `Move`,
which the client follows behind the loading screen.

- It's open on its hours, from `common/content/campus.txtpb`, every day at 19:00 UTC for 30 minutes, and
  whenever an admin or a game master calls it open, until a time, in Redis's `campus:<world>`,
  which Redis drops as the call ends (`server/battles.h`, `scripts/campus.sh`, and `/battle` in
  the chat). It works out which once a second, in its
  tick (`ClosesAt`, in `common/content/campus.h`), and says so as it changes: "Campus Martius is open
  until 19:30 UTC", and "Campus Martius has closed". The clock is the servers', in UTC.
- It registers with Consul as its world's instance, `Ember-7779`, with `campus`, `1`, and
  `closes`, when it closes, in seconds since the epoch, or 0 while it's closed, in its Meta, and
  registers again as `closes` changes. `Consul::Worlds` leaves it out, so the login server lists the
  world at its own newest instance, and a world that stops hands its players over to that, and each
  of the world's instances finds it by the world's name, `Consul::Campus`, every two seconds, on its
  heartbeat's thread. The gateway lets a page reach it, as it does any instance.
- A world sends a sworn player there as they ask their faction's herald, while Consul has it open
  with over a minute left (see [Gameplay](gameplay.md#campus-martius)). It takes only those sworn to
  a faction with a base, at that base, and turns anyone else away, with their lease released.
- It saves its players where they came from, by their herald, as a dungeon's are saved outside it,
  so nothing in Redis or MySQL ever has anyone in Campus Martius, and a player who logs out there
  logs in again in their world. A world that finds a player saved in a land it doesn't run, as
  nothing should save, puts them in the middle of the Meadows.
- Each second while it's closed, it sends everyone there back to its world's newest instance, as
  Consul has it, those who come in as it closes too, and without one, closes their sessions, which
  saves them by their herald.
- Stopping it, as a deploy does, hands its players over to its world's newest instance, as any
  instance's stopping does, and their battle's over. A deploy of the world itself leaves Campus
  Martius alone, and its players go back to whichever instance is newest as it closes.
- A crash loses what an instance's crash loses elsewhere. Their leases run out in ten seconds, and
  Redis has them by their herald, from its last tick. The kills it counted go with it, as they're kept in memory.
- Its battle land's world has the field, `Field` in `server/field.h`, whose standards' bosses are
  entities in a registry of EnTT's, made of components. A warden is the `Monster` its kind makes,
  the world's own boss, with the standard it `Holds`, the `Side` it fights for, none for a warden, a
  faction's for a guardian, its `Contest`, what each faction's blows have taken from it, and its
  `Unit`, the id the clients know it by, from the same count as the world's monsters' ids. Each
  tick, after the players' blows, `Settle` gives a standard whose boss fell to the faction that took
  the most from it, and raises its next boss once the fallen one has lain five seconds, and then
  each boss thinks as the world's bosses do, every tick, through the monsters' own `Act`, among the
  players its side fights. A tower is a `Tower`, its kind, place and health, with its faction's
  `Side` and a `Contest`, and nothing that thinks. `Raze` gives a tower that fell to the faction
  that took the most from it, and marks it `Razed`, so it stays down, and `Mend` makes a tower whole
  again a minute after its last blow. The field keeps each faction's score too, from the kills, the
  standards and the towers taken. The world's other lands have no field. Each time Campus Martius
  opens, its field starts again from the campus file, with a warden at each standard, none held,
  every tower standing and no score, and a deploy or a crash loses all of it, as it does the
  kills. EnTT is fetched at its version 4.0.0,
  pinned by its hash, and the world's rules take it, headers alone, so the browser's build does too.

Why Campus Martius is its world's instance, on a server of its own, open on a schedule, is
[decision 48](decisions/0048-campus-martius-is-its-worlds-instance-with-one-land-open-on-a-schedule.md),
and why players go there by their herald, with a `Move`, are saved by them, and are sent home as it
closes, [decision 49](decisions/0049-players-go-to-campus-martius-by-their-herald-are-saved-by-them-and-sent-home-as-it-closes.md),
and why its standards' bosses are entities in EnTT, with the monsters' ids,
[decision 53](decisions/0053-campus-martiuss-standards-bosses-are-entt-entities-with-the-monsters-ids.md).

## Walking by yourself

A double click on the ground, or a click on the map, walks you there by yourself, around what's in
the way. The client sends where (`Input.walk_to`), and the world finds the way and walks you along
it, a step each tick, at a run. The keys, a swing or a skill call the walk off, and so do dying and
going into another land.

- `common/terrain/paths.h` marks a metre square of a land as one a player can walk on when its middle,
  and four points 35 centimetres around it, are walkable, which keeps the way clear of the tree
  trunks.
  The world's copies of a land share its squares, made once, as the copies are made, in about ten
  milliseconds.
- A walk with nothing in the way goes straight, with no search. Otherwise, A* finds the shortest
  way over the squares. The squares to look at next wait in a priority queue, ordered by the cost
  so far plus the octile distance left, as far diagonally as it can and then straight. Each square
  has eight neighbours, and the way doesn't cut the corner between two squares that touch at it.
- A search looks at 40,000 squares at most, then goes as near as it got. On Ember's Meadows, a
  search from the middle to anywhere on the island takes about a quarter of a millisecond, and the
  slowest about two and a half, against a tick of fifty.
- The way is straightened to the places where it turns, by going from where you are, on to the
  farthest square still in sight, and again from there.
- The cost of each square and where it was reached from stay from one search to the next, and count
  only while stamped with the number of the search going on, so a search clears and allocates
  nothing.
