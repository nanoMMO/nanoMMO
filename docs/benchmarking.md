# Benchmarking and profiling

| To measure | Run | It needs |
|---|---|---|
| The time of a frame in each land and with a crowd | `nanommo_client_bench` ([Frames of the client](#frames-of-the-client)) | A graphics card |
| The time and memory to load a land | `nanommo_client_bench lands` ([What a land costs the client](#what-a-land-costs-the-client)) | A graphics card |
| The browser client, from opening the page on | `tools/bench/web.mjs` ([In a browser](performance.md#in-a-browser)) | Node.js, Chrome and the [web build](web.md) |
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
each player and monster once a tick, and sessions write those bytes plus the client's id. Most
of the tick is the kernel sending packets, which is why a player gets what is near them
([What each player gets](networking.md#what-each-player-gets)).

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
  four datagrams a world ([What the budget saves](measurements.md#what-the-budget-saves)), and it goes with their
  number.

## What a land costs the client

`nanommo_client_bench lands` measures what each land costs before its first frame, in a hidden window. It
times `Terrain` and the parts of `Renderer::set_terrain`, reads the bytes in use from the allocator and
adds up the buffers and textures of the OpenGL context, and prints the tables below with the memory after
each part besides.

```bash
./build/bin/nanommo_client_bench lands       # the fastest of 5 runs, of the world with the seed 1
./build/bin/nanommo_client_bench lands 3 7   # of 3 runs, with the seed 7
```

These are from a Mac mini with an Apple M4 Pro (8 performance and 4 efficiency cores) and 64 GB on January 1, 2027.
The times are those of the fastest of five runs.

| Milliseconds | Meadows | Ashlands | Crypt | Campus Martius | Candlemere |
|---|---|---|---|---|---|
| `Terrain` | 22 | 13 | 7 | 21 | 15 |
| `set_terrain` | 915 | 155 | 333 | 134 | 901 |
| Its ground colors | 20 | 9 | 9 | 11 | 13 |
| Its undergrowth | 119 | 30 | 22 | 0 | 73 |
| Its buildings | 113 | 0 | 0 | 1 | 1 |
| Its chunks, with the ground, trees, rocks and houses | 477 | 84 | 166 | 53 | 363 |
| Its map of the ground | 37 | 19 | 29 | 31 | 55 |
| Its castle | 0 | 0 | 101 | 0 | 372 |
| Its forts | 0 | 0 | 0 | 33 | 0 |
| Its water | 8 | 2 | 2 | 2 | 2 |
| Its floating islands | 99 | 0 | 0 | 0 | 0 |
| Its grass | 30 | 9 | 0 | 0 | 11 |
| Its lamps, animals and machines | 7 | 1 | 0 | 2 | 6 |

| MB | Meadows | Ashlands | Crypt | Campus Martius | Candlemere |
|---|---|---|---|---|---|
| `Terrain` in RAM | 2.3 | 0.5 | 0.6 | 5.7 | 0.8 |
| The scene in RAM | 34 | 11 | 6 | 14 | 22 |
| The most in RAM while it's built | 334 | 70 | 157 | 54 | 329 |
| Its vertices on the GPU | 326 | 51 | 175 | 72 | 422 |
| Its textures on the GPU | 7.4 | 4.9 | 2.4 | 2.4 | 5.0 |

- The quality leaves all of this as it is, since `set_terrain` builds the same scene for each and the
  drawing then leaves parts of it out. The targets that a frame is drawn to take 48 MB at 1920×1080 on low
  and medium, and 54 on high.
- The renderer takes another 23 MB of RAM, 10 MB of vertices and 18 MB of textures for the players and the
  effects, whichever the land. Creatures, mounts, clothes and hairstyles are made when they're first seen, or behind
  the loading screen for the creatures of the land.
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
