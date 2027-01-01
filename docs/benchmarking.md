# Benchmarking and profiling

| To measure | Run | It needs |
|---|---|---|
| The time of a frame in each land and with a crowd | `nanommo_client_bench` ([Frames of the client](#frames-of-the-client)) | A graphics card |
| The time and memory to load a land | `nanommo_client_bench lands` ([What a land costs the client](#what-a-land-costs-the-client)) | A graphics card |
| A tick for up to 1,000 players in one field, without sockets | `nanommo_network_bench data crowds` ([Crowds without sockets](#crowds-without-sockets)) | One core |
| Bandwidth and smoothness over a link with loss | `nanommo_network_bench data 106 30` ([What a crowd costs and how it looks](#what-a-crowd-costs-and-how-it-looks)) | One core |
| The servers with bots that log in and play | `tools/bench/load.sh` ([Load](#load)) | The stack of `compose.yaml` with Prometheus |
| Servers that run already, such as hosted ones | `tools/bench/sample.py` ([Running servers](#running-servers)) | Docker and Python 3 on that machine |
| Packet loss | `tools/bench/loss.sh` ([Networking](networking.md)) | The stack of `compose.yaml` |
| Faults, such as a Redis that hangs | `tools/bench/chaos.sh` ([Chaos experiments](#chaos-experiments)) | The stack of `compose.yaml` |
| Which code a tick spends its time in | perf, Pyroscope or Tracy ([Profiling the server](#profiling-the-server)) | The stack of `compose.yaml` |

Build with the `release` preset, since a debug build takes several times as long, and compare runs on one
otherwise idle machine.

## Load

`tools/bench/load.sh` adds bots to the stack from `compose.yaml` in steps, 250 by default, and after
each step queries Prometheus over the last 25 seconds. It needs `curl` and `jq`, and prints one JSON
object per step.

| Field | Meaning |
|---|---|
| `players` | Players online |
| `ticks_per_second` | Ticks the server ran a second |
| `p50_ms`, `p99_ms` | The tick's p50 and p99 |
| `sent_mb_per_second` | Megabytes sent a second |
| `save_p99_ms` | p99 of saving the players |
| `monsters_us`, `monsters_thinking` | The monsters' mean time in a tick, and how many thought in each |
| `broadcast_ms`, `delta_ms` | Mean time a tick took putting the worlds together and sending them, and the part spent finding what each client has already |
| `world_bytes`, `world_p99_bytes` | Mean and p99 bytes of each client's world a tick |
| `client_kb_per_second` | Kilobytes of worlds a player gets a second |
| `held_percent` | Share of the players and monsters in the worlds that the budget held back |
| `field_us` | Campus Martius field's mean time a tick |
| `kills_per_minute`, `captures_per_minute`, `towers_per_minute` | Campus Martius kills, standards taken and towers taken, none outside it |

```bash
docker compose up -d --build
mkdir -p tools/bench/results
tools/bench/load.sh 250 10 > tools/bench/results/before.json
```

With `campus`, the bots fight in Ember's Campus Martius, which has to be open, and the script
measures it alone by `campus="1"`, each step waiting up to two minutes for its bots to march in.

```bash
scripts/campus.sh Ember 30
tools/bench/load.sh 100 3 campus > tools/bench/results/campus.json
```

The server keeps up at 20 ticks a second, and a tick over its 50 ms delays the next.

## Running servers

`tools/bench/sample.py` reads the CPU time, memory and network of all containers of a Compose project and the
servers' `/metrics` at the start and at the end, and prints what happened in between as Markdown tables. It
runs `docker exec` twice per container and leaves the servers as they are.

```bash
tools/bench/sample.py 900                                     # 15 minutes of the project nanommo
ssh debian@203.0.113.7 python3 - 900 < tools/bench/sample.py  # the same on a server
```

| Table | Columns |
|---|---|
| Containers | CPU, where one busy core is 100%, memory, and KB received and sent a second |
| Worlds | Players (the mean of start and end), monsters, ticks a second, the mean, p50 and p99 of a tick, KB sent a second for each player, and the players dropped |
| A tick | Its mean time spent on the worlds of the clients, on the delta within that, on saving to Redis, on the monsters and on the rest |

The p50 and p99 are interpolated within the buckets of a histogram, whose bounds make them coarse. A sample
under ten minutes has too few slow ticks for a steady p99.

## Frames of the client

`nanommo_client_bench` draws the game at 1920×1080 in a hidden window, in the morning, and moves the clock by
1/60 s a frame. In each land it goes to eight places on a spiral from the middle to the edge, and at each the
view turns once around the player. The town is drawn again with 25 to 200 other players in four outfits, who
run in circles around the camera.

```bash
./build/bin/nanommo_client_bench        # 480 frames per land and quality
./build/bin/nanommo_client_bench 960 7  # 960 frames, with the seed 7
```

| Column | Meaning |
|---|---|
| Low, Medium, High, Median | Median of a frame, from posing the figures until the GPU has finished |
| p99 | The time that 1% of the frames go over |
| Main thread | Median of the part on the processor, until the last command is handed to the driver |
| Of that, animating | Median of posing the figures, within the main thread |
| Draw calls, Triangles | Mean of a frame on High |

The bench waits for the GPU after each frame, which adds the time of the processor and of the GPU. In the game
the two overlap, and the longer one sets the frame rate.

## Crowds without sockets

`nanommo_network_bench data crowds` runs a world with 50 to 1,000 players in one field of 70 m and does the
work of a tick for them in one process and on one thread, with the crowd described in
[What a crowd costs and how it looks](#what-a-crowd-costs-and-how-it-looks).

```bash
./build/bin/nanommo_network_bench data crowds     # 15 seconds of the world per crowd
./build/bin/nanommo_network_bench data crowds 30
```

| Column | Meaning |
|---|---|
| Mean tick, p99 | The four parts below together |
| The world's step | The rules of the world, with movement, fights and monsters |
| Serializing | Writing each player and monster once |
| Choosing for each client | Finding what each client lacks and what fits its budget ([Networking](networking.md#a-budget-for-each-client)) |
| Cutting into datagrams | Copying the pieces into datagrams |
| A player a second | Kilobytes of worlds that a client gets |

It leaves out the sockets, saving and the messages over TCP, which `load.sh` includes.

## Profiling the server

`compose.profile.yaml` runs the server from the `profile` image, built with Tracy's client, perf and
Brendan Gregg's flame graph scripts. perf needs the capabilities `PERFMON` (sampling the server and
kernel) and `SYSLOG` (kernel symbols). All code has frame pointers for perf's stack walks.

```bash
export COMPOSE_FILE=compose.yaml:compose.profile.yaml
docker compose up -d --build server
BOTS=1250 RAMP=60 docker compose up -d bots
docker compose exec server profile.sh before 10
```

`COMPOSE_FILE` makes the shell's compose commands read both files, the override last, which stops
`docker compose up -d bots` restarting the server from `compose.yaml`. `profile.sh` samples for ten
seconds and writes the flame graph `profile/before.svg` and its collapsed stacks.

[Pyroscope](https://github.com/grafana/pyroscope) profiles the servers continuously. Alloy samples
our server containers' processes with eBPF and sends demangled stacks at a 15 s interval
(`monitoring/config.alloy`), the servers' code unchanged. It runs privileged in the host's process
namespace (on a Mac, Docker's Linux VM) to load the program and read other containers. The server
dashboard ends with a flame graph of the worlds' CPU, and Pyroscope's page is http://localhost:4040.

With bots on the server's machine, the flame graph includes their receiving, because the kernel
delivers a datagram over Docker's network inside the server's `udp_sendmsg` call. Remote players cost
the server the sending alone.

[Tracy](https://github.com/wolfpld/tracy) shows a tick as a frame with these zones.

- The inputs, the wars' and Campus Martius's hours, the copies' step with its monsters, saving, the
  leases, the worlds, the events, chat, bags, quests, guilds, trades and duels.
- Within the worlds, a zone per copy for serializing and views, and per client `Delta` (what the
  client has and what fits its budget, with `budget` inside, the most owed first), `split` (cutting
  the world into datagrams) and `send`.
- Between ticks, a zone per client message.

Tracy's client, in the profile image, records once a profiler of the same release, 0.15.0,
connects (on a Mac `brew install tracy`, then `localhost`, port 8086). Tracy's `capture` and
`csvexport`, built from source, record from the command line and export zone times.

The broadcast once serialized the whole world per client, quadratic in players. It now serializes
each player and monster once a tick, and sessions write those bytes plus the client's own id. Most
of the tick is the kernel sending packets, which is why a player gets what is near them
([What each player gets](networking.md#what-each-player-gets)).

## What the monsters cost

A world times its monsters a tick on the wall clock and counts those that thought (`Thinking`,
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

- Thinking less on its own (measured earlier that day) took the war's monsters from 326 to 241 µs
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
  change the bots keep up, and at 800 the server sends less than with its change alone.
- At 400 the tick was higher with both changes than with the server's alone, sending 69 MB a second
  against 37. Two runs of episode 101's code differed by more at 400 (31 and 47 ms, another job
  sharing the Mac in one).
- In Tracy at 1,200 bots with both changes, sending takes 39 ms of a 72 ms tick and the delta 6.6 ms.

Versions from episode 46 to 102, each built and run by its own compose file and loaded to 600 bots,
had these mean ticks at 400 bots.

| Episode | 46 | 69 | 70, delta worlds | End of 70 | 82, 83, 90 | 101 | 102, server change | 102, both |
|---|---|---|---|---|---|---|---|---|
| Mean tick at 400 bots | 9.6 ms | 12 ms | 29 ms | 21 ms | 21 to 22 ms | 24 ms | 14 ms | 16 ms |

## What the budget saves

Episode 103 measured client worlds and pieces as before, on the same Mac. The first number is
episode 102's code, where a client got all changed things near it whole, the second a budget of
2,400 bytes of whole players and monsters a tick, the most owed first
([Networking](networking.md#a-budget-for-each-client)).

| Bots | Ticks a second | The tick (mean) | Its p99 | Each client's world a second | Held back | Sent a second |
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

## What a crowd costs and how it looks

`nanommo_network_bench` puts a crowd round its clients in one process, with the world, the
serializing, the budget and `Split` of the server and the `Parts` and `Interpolation` of the client. A
leader runs about a field of 70 m, the others keep up beside them as the bots of a town do, and one in
five fights the 40 monsters they come past. A link in memory delays and loses the datagrams and the
inputs that acknowledge them. Its clock runs as fast as the machine can, which makes runs of the same
code give the same numbers but for the times.

```bash
cmake --build build --target nanommo_network_bench
build/bin/nanommo_network_bench data 106 30
build/bin/nanommo_network_bench data 500 9
```

The first number is the code before places went apart
([Networking](networking.md#only-whats-changed)), the second the code after it, on an Apple M4 Pro
that other jobs shared. The choosing is the time a tick takes to find what all the clients lack and
what goes to them. Four of the clients draw at 60 frames a second, and each unit they draw is compared
with where the world had it at that time. Its speed is off when it differs by more than 1 m/s from the
true one in a frame. The delay runs from the server having a unit somewhere to a client drawing it
there.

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
- At 500, 102 units a world still wait their turn, and 314 go as places. The farthest wait the
  longest, and the client draws them walking on meanwhile. Over 15 seconds, with more of them in
  fights, the speeds are off for 0.18% on the even link and 0.61% on the worst.
- With all 1,200 bots within the field, which is past what a tick has time for, the choosing goes from
  71 to 53 ms, the datagrams of a world from 7.9 to 4 and the speeds off from 77 to 8%.
- The bench leaves out sending. Tracy had that at 16 ms of a 60 ms tick with 1,200 bots, over three or
  four datagrams a world ([What the budget saves](#what-the-budget-saves)), and it goes with their
  number.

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

- A drop costs the GPU about 14 µs, a third of which is its pixels. The rest is its triangles, 700 for
  a sword and 1,140 for three bones. The grass that it presses and its glint cost less than the runs
  vary by.
- `LyingDrops::Update` takes 4 µs a frame for the 200.
- Shadows of drops reached 16 m at first, where 200 drops took 12.8 ms of the GPU.

## What a land costs the client

`nanommo_client_bench lands` measures what each land costs before its first frame, in a hidden window. It
times `Terrain` and the parts of `Renderer::set_terrain`, reads the bytes in use from the allocator and
adds up the buffers and textures of the OpenGL context, and prints the tables below with the memory after
each part besides.

```bash
./build/bin/nanommo_client_bench lands       # the fastest of 5 runs, of the world with the seed 1
./build/bin/nanommo_client_bench lands 3 7   # of 3 runs, with the seed 7
```

These are from a Mac mini with an Apple M4 Pro (8 performance and 4 efficiency cores) and 64 GB, which a running
game shared, on January 1, 2027. The times are those of the fastest of three runs.

| Milliseconds | Meadows | Ashlands | Crypt | Campus Martius | Candlemere |
|---|---|---|---|---|---|
| `Terrain` | 23 | 13 | 8 | 18 | 16 |
| `set_terrain` | 1,075 | 170 | 362 | 208 | 1,064 |
| Its ground colors | 22 | 10 | 10 | 36 | 14 |
| Its undergrowth | 106 | 28 | 21 | 0 | 67 |
| Its buildings | 116 | 0 | 0 | 4 | 1 |
| Its chunks, with the ground, trees, rocks and houses | 537 | 96 | 185 | 95 | 414 |
| Its map of the ground | 39 | 21 | 31 | 32 | 58 |
| Its castle | 0 | 0 | 109 | 0 | 480 |
| Its forts | 0 | 0 | 0 | 34 | 0 |
| Its water | 9 | 2 | 3 | 2 | 3 |
| Its floating islands | 201 | 0 | 0 | 0 | 0 |
| Its grass | 29 | 11 | 0 | 0 | 12 |
| Its lamps, animals and machines | 7 | 1 | 0 | 2 | 6 |

| MB | Meadows | Ashlands | Crypt | Campus Martius | Candlemere |
|---|---|---|---|---|---|
| `Terrain` in RAM | 2.3 | 0.5 | 0.6 | 0.6 | 0.9 |
| The scene in RAM | 34 | 11 | 6 | 13 | 23 |
| The most in RAM while it's built | 472 | 71 | 175 | 54 | 387 |
| Its vertices on the GPU | 326 | 51 | 175 | 72 | 422 |
| Its textures on the GPU | 7.4 | 4.9 | 2.4 | 2.4 | 5.0 |

- The quality leaves all of this as it is, since `set_terrain` builds the same scene for each and the
  drawing then leaves parts of it out. The targets that a frame is drawn to take 48 MB at 1920×1080 on low
  and medium, and 54 on high.
- The renderer takes another 46 MB of RAM, 33 MB of vertices and 18 MB of textures for the players and the
  effects, whichever the land. Creatures, mounts and hairstyles are made when they're first seen, or behind the
  loading screen for the creatures of the land.
- A corner of the still land takes 36 bytes, and triangles don't share theirs. The castle of Candlemere takes more
  than half of the vertices of its land.
- `Spread` (`client/render/spread.h`) divides three parts of the work between up to eight threads, which are the rounded
  normals of large meshes (`RoundNormals`), the light in the rooms of a castle and the light of lamps on a town. They
  take a fifth of the loading time. In a browser the main thread does this work alone.
- Programs are compiled for the first land that draws with them, and the next land takes them from the `ProgramPool`
  ([Shaders](shaders.md)). The times in the table are those of a land that finds its programs there.
- Sending meshes to the GPU takes about 2% of the time.
- `FreeCopies` (`client/render/triangles.h`) lets go of the copies of a mesh. The ground map and the lights
  of the windows read those of the chunks, which go once both have.

## What Campus Martius's field costs

Episodes 104 and 105 measured Campus Martius on the same Mac, bots local, each build on a fresh
stack, with `load.sh 100 3 campus` (a third of the bots per faction, marching in from Ember). The
first number is episode 103's game with episode 104's metrics, bots fighting in the middle. The
second adds episode 104's four standards with wardens and guardians and episode 105's bots, one in
two fighting a nearby rival first. Tick means cover the last 25 seconds of each step.

| Bots in Campus Martius | Ticks a second | The tick (mean) | Its p50 | The field a tick | Each client's world a second | Held back | Kills a minute | Standards taken a minute |
|---|---|---|---|---|---|---|---|---|
| 100 | 20 → 20 | 3.76 → 4.01 ms | 3.8 → 4.0 ms | none → 17 µs | 27 → 29 KB | 1.4% → 1.4% | 120 → 87 | none → 0 |
| 200 | 20 → 20 | 6.29 → 7.05 ms | 7.0 → 7.4 ms | none → 37 µs | 50 → 61 KB | 6.2% → 21.6% | 240 → 98 | none → 2.7 |
| 300 | 20 → 20 | 10.56 → 11.04 ms | 13.4 → 14.1 ms | none → 49 µs | 63 → 66 KB | 20.7% → 32.6% | 313 → 134 | none → 2.7 |

- The field (four bosses thinking, blows on them, standard holders) takes 49 µs a tick at 300 bots,
  under half a percent, growing with players near the bosses, as a boss scans its cell and the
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

| Bots in Campus Martius | Ticks a second | The tick (mean) | Its p50 | The field a tick | Each client's world a second | Held back | Kills a minute | Towers taken a minute |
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

## Chaos experiments

`tools/bench/chaos.sh` puts in one fault while bots play and reports how the game responded. What
that means for the objectives, and what each experiment found, is in [Reliability](reliability.md).
It needs the stack from `compose.yaml` running, monitoring included.

```bash
docker compose up -d --build login server frost saver prometheus loki tempo alloy grafana alertmanager mailpit
mkdir -p tools/bench/results
tools/bench/chaos.sh redis-pause 5 > tools/bench/results/redis-pause.json
```

| Variable | Default | Meaning |
|---|---|---|
| `BOTS` | 100 | Bots playing |
| `RAMP` | 30 | Seconds to spread their arrival over |
| `PROBES` | 10 | Bots logging in during the fault |
| `DELAY` | per experiment | MySQL delay in ms, for `mysql-slow` and `war-replay` |
| `WAR_READY_TIMEOUT` | 3600 | Seconds `war-replay` waits for the first new scored kill, including time for fresh leaders to earn the guild fee |
| `KEEP_BOTS` | | `1` leaves the bots running for the next experiment, saving their ramp |

Steady means both worlds at 20 ticks a second, the bots' newest worlds under 200 ms old, all bots
in, no duplicated item, and the last good flush under 15 s old. The script waits for steady, puts the
fault in while the probes log in, removes it after the given seconds, and waits up to three minutes
for steady again. The report covers the fault to 15 s after it, extended until Prometheus has
scraped all services again, frozen ones included.

| Field | Content |
|---|---|
| `ticks` | By world, ticks owed (20 a second), run, run within 50 ms, missed (owed but late) and run late, from Prometheus samples and their timestamps |
| `players_dropped` | By world |
| Bots' world age | p99 and worst |
| Bots connected | The fewest, and how many after |
| `logins` | The login server's count by result, with those over 5 s, or null when Prometheus could not scrape the login server at either end |
| `bot_logins` | The bots' count |
| Saver, items, spans | How far behind the saver got, the most items held twice, spans dropped |
| Errors | `stderr` lines by service in the window and in as long before it |
| Alerts | Those firing or pending |
| Traces | Those Tempo kept with an error, and the slowest, by id, which open in Explore or at http://localhost:3200/api/traces/<id> |
| `recovered_after_s` | Seconds from taking the fault out to steady |
| Timeline | At 2 s steps, each world's ticks a second, the bots' world age and the bots connected |

| Experiment | Fault | Seconds |
|---|---|---|
| `redis-pause` | Redis hangs, as `docker pause` freezes its container | 5 |
| `redis-down` | Redis stops, and starts again | 7 |
| `mysql-pause` | MySQL hangs | 15 |
| `mysql-slow` | MySQL answers `DELAY` milliseconds late, 50, through netem in its network | 60 |
| `saver-kill` | MySQL hangs, the bots leave, and the saver is killed as it waits with them. The report counts the bots whose rows in MySQL differ from Redis, `stale_in_mysql` | 8 |
| `war-replay` | Once the two guilds have scored a kill, MySQL answers `DELAY` milliseconds late (200), the bots leave, and Redis hangs once the saver has taken a batch with kills, before it can remove them from the stream. The report has `war_kills`, the kills the worlds counted in the run, and what the war scores came to | 10 |
| `login-pause` | The login server hangs | 20 |
| `consul-down` | Consul stops, and starts again | 30 |
| `telemetry-pause` | Alloy hangs, which stops logs and spans | 60 |

Runs appear on the reliability dashboard, http://localhost:3000/d/nanommo-reliability, as
annotations.

The script refuses a stack started with `compose.prod.yaml` (named by `.env` on a server) and a
remote `DOCKER_HOST`, because faults go in staging. The fault is removed however the script ends, and
a backstop removes it shortly after the planned end if the script is killed.
`tools/bench/chaos.sh restore` clears leftover paused containers, delays, stopped services, backstops
and bots.
