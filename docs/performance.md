# Performance

A server has 50 ms for a tick, since it runs 20 a second, and a client has 16.7 ms for a frame at 60 frames a
second. This page has what both take on the machines below, measured on December 31, 2026 and January 1, 2027
with builds of the `release` preset. [Benchmarking and profiling](benchmarking.md) describes the programs behind
the numbers and [Measurements behind decisions](measurements.md) has what single changes saved.

## Machines

| | Desktop | Server |
|---|---|---|
| Machine | Mac mini of 2024 (Mac16,11) | Oracle Cloud VM under KVM |
| Processor | Apple M4 Pro, 8 performance and 4 efficiency cores | 2 vCPUs, one core with two threads of an AMD EPYC 9J14 |
| Graphics | 16 cores, shared memory | None |
| Memory | 64 GB | 11 GiB and 4 GB of swap |
| System | macOS 27.0.1 | Ubuntu 24.04.5 |
| Compiler | Apple clang 21 | GCC 15.2 in Docker |

The server hosts the public game. Its two vCPUs run four worlds, the login server, the gateway, the saver, MySQL,
Redis, Consul, the website, and the bots that live in the town.

## A hosted world

`tools/bench/sample.py` took these on the server while people and bots played.

| Sample | World | Players | Monsters | Ticks a second | Mean tick | p50 | p99 | Sent a second for each player | One vCPU |
|---|---|---|---|---|---|---|---|---|---|
| 10 minutes without an event | Ember | 49 | 826 | 20.0 | 4.17 ms | 3.92 ms | 17.3 ms | 9.7 KB | 13.4% |
| 15 minutes with a war of two guilds | Ember | 61 | 824 | 20.0 | 4.63 ms | 4.19 ms | 16.8 ms | 10.0 KB | 12.9% |
| 15 minutes with a battle of the factions | Ember | 26 | 903 | 20.0 | 1.13 ms | 0.72 ms | 8.60 ms | 4.4 KB | 5.2% |
| The same | Campus Martius | 30 | 0 | 20.0 | 2.29 ms | 2.11 ms | 9.32 ms | 16.4 KB | 9.4% |
| The battle two hours later, with other work on the machine | Campus Martius | 30 | 0 | 20.0 | 6.14 ms | 4.95 ms | 27.9 ms | 13.6 KB | 12.9% |
| 15 minutes without an event, with positions saved once a second | Ember | 34 | 831 | 20.0 | 1.71 ms | 1.68 ms | 7.35 ms | 3.9 KB | 8.2% |

The mean tick divides into these parts.

| Sample | Worlds put together and sent | Of that, the delta | Saving to Redis | Monsters | The rest |
|---|---|---|---|---|---|
| Without an event | 1.74 ms | 0.30 ms | 1.49 ms | 0.29 ms | 0.65 ms |
| War of two guilds | 2.02 ms | 0.41 ms | 1.42 ms | 0.37 ms | 0.82 ms |
| Battle, Campus Martius | 1.26 ms | 0.22 ms | 0.21 ms | 0.00 ms | 0.81 ms |
| The battle two hours later | 2.53 ms | 0.34 ms | 0.38 ms | 0.01 ms | 3.22 ms |
| Positions saved once a second | 0.88 ms | 0.09 ms | 0.24 ms | 0.29 ms | 0.29 ms |

- Over 73 minutes and 87,621 ticks of Ember, 98.5% took less than 10 ms, 99.9% less than 20 ms, and one took more
  than 50 ms.
- Saving is a round trip to Redis at the end of a tick, with the players who changed in it
  ([Saving players](saving.md)). The last sample is of the version that saves the position of a walking player
  once a second in place of 20 times, which takes 7 µs of a tick per player where the first sample took 30
  ([Saving positions once a second](measurements.md#saving-positions-once-a-second)).
- The world kept 20 ticks a second in all samples and dropped no player.
- The two battles ran the same version with as many players. Other programs kept the load average of the machine at 3.4
  during the second one, on two vCPUs, and a tick took 6.1 ms.
- A world without players takes 0.05 to 0.15 ms a tick and 2.4 to 3.0% of a vCPU.

The containers used this much of the machine in the ten minutes without an event.

| Container | One vCPU | Memory |
|---|---|---|
| Ember, with 49 players | 13.4% | 79 MB |
| Each of the three worlds without players | 2.4 to 3.0% | 68 MB |
| Gateway | 0.1% | 5 MB |
| Login server | 0.4% | 6 MB |
| Saver | 0.1% | 7 MB |
| Redis | 5.5% | 232 MB |
| Consul | 5.1% | 219 MB |
| MySQL | 3.2% | 1,165 MB |

## A crowd in one field

`nanommo_network_bench data crowds` puts all players within a field of 70 m, where each sees the most of the
others, and does the work of a tick for them on one thread. Sockets, saving and the messages over TCP are left out.

| Players | Desktop, mean tick | p99 | Server, mean tick | p99 | Sent a second for each player |
|---|---|---|---|---|---|
| 50 | 0.13 ms | 0.15 ms | 0.30 ms | 0.43 ms | 10 KB |
| 100 | 0.30 ms | 0.44 ms | 0.81 ms | 1.53 ms | 17 KB |
| 200 | 0.80 ms | 1.49 ms | 1.93 ms | 4.05 ms | 33 KB |
| 400 | 2.70 ms | 3.69 ms | 6.87 ms | 14.3 ms | 56 KB |
| 600 | 5.49 ms | 6.84 ms | 14.4 ms | 31.7 ms | 65 KB |
| 800 | 9.05 ms | 10.7 ms | 23.5 ms | 42.8 ms | 74 KB |
| 1,000 | 13.4 ms | 15.2 ms | 34.9 ms | 86.7 ms | 81 KB |

- Choosing what each client gets takes 78% of the tick at 1,000 players, since each of them is compared with the
  others near them ([A million pairs a tick](networking.md#a-million-pairs-a-tick)). The step of the world takes 0.9 ms
  of the 13.4.
- The budget of 2,400 bytes a tick for whole players and monsters
  ([Networking](networking.md#a-budget-for-each-client)) flattens what a player gets from 400 players on.
- The server ran the bench beside the live game, on a vCPU that shares its core with the other one. Its p99 has the
  interruptions by the game in it, and a row is the better one of two runs.

## Players with connections

The servers, MySQL, Redis, Consul and Prometheus run in Docker on the desktop, beside up to ten containers of bots
that log in over TLS, hunt, do quests and chat. `tools/bench/load.sh 100 10` adds 100 bots at a time and measures
25 seconds of each step. They all play in one world, which has one thread.

| Players | Ticks a second | Mean tick | p99 | Worlds put together and sent | Of that, the delta | Sent a second for each player | Held back by the budget |
|---|---|---|---|---|---|---|---|
| 100 | 20.0 | 5.0 ms | 12.7 ms | 2.6 ms | 0.7 ms | 16 KB | 0.0% |
| 200 | 20.0 | 7.2 ms | 18.6 ms | 4.4 ms | 1.2 ms | 27 KB | 0.0% |
| 300 | 20.0 | 9.9 ms | 19.8 ms | 6.0 ms | 1.8 ms | 35 KB | 0.0% |
| 400 | 20.0 | 12.8 ms | 19.9 ms | 8.0 ms | 2.5 ms | 39 KB | 0.1% |
| 500 | 20.0 | 16.1 ms | 19.9 ms | 10.6 ms | 3.2 ms | 43 KB | 0.2% |
| 600 | 20.0 | 20.2 ms | 29.9 ms | 13.3 ms | 4.5 ms | 46 KB | 3.4% |
| 700 | 20.0 | 23.8 ms | 29.9 ms | 16.2 ms | 5.7 ms | 47 KB | 7.5% |
| 800 | 20.0 | 27.7 ms | 39.3 ms | 19.6 ms | 7.0 ms | 49 KB | 11.8% |
| 900 | 20.0 | 33.3 ms | 39.9 ms | 22.9 ms | 8.3 ms | 50 KB | 14.7% |
| 1,000 | 20.0 | 37.3 ms | 49.4 ms | 26.2 ms | 9.6 ms | 52 KB | 16.9% |

These 1,000 players are divided over a battle of the factions, a war of two guilds with 50 players each, and the
hunting, the quests and the town of the Meadows. They were measured for three minutes with `tools/bench/sample.py`.

| World | Players | Monsters | Ticks a second | Mean tick | p99 | Sent a second for each player | One core | Memory |
|---|---|---|---|---|---|---|---|---|
| Campus Martius, with the battle | 346 | 0 | 20.0 | 9.5 ms | 19.8 ms | 33.6 KB | 27% | 158 MB |
| Ember, with the war and the others | 654 | 824 | 20.0 | 25.0 ms | 29.9 ms | 53.9 KB | 57% | 274 MB |

- Ember keeps 20 ticks a second with 1,000 players. A tick then takes 37.3 of its 50 ms, which leaves little room for
  more.
- The worlds of the clients are 70% of the tick at 1,000 players, and saving to Redis takes 1.5 ms of it.
- From 500 players on, the budget holds back players and monsters that are far from a client, and sends them in a later
  tick. At 1,000 it held back 16.9% of them.
- A world with 1,000 players sends 52 MB a second, which is 0.4 Gbit/s.

## Frames

`nanommo_client_bench` draws eight places of each land in the morning at 1920×1080 on the desktop, and turns the
view once around at each. It waits for the GPU after a frame, which adds the time of the processor and of the GPU
([Frames of the client](benchmarking.md#frames-of-the-client)).

| Land | Low | Medium | High | High, p99 | High, main thread | Draw calls | Triangles |
|---|---|---|---|---|---|---|---|
| Meadows | 5.7 ms | 6.4 ms | 8.7 ms | 12.5 ms | 1.5 ms | 331 | 2.09 million |
| Ashlands | 4.3 ms | 4.9 ms | 6.0 ms | 7.4 ms | 1.2 ms | 223 | 1.00 million |
| Crypt | 1.2 ms | 3.5 ms | 1.4 ms | 11.0 ms | 0.5 ms | 34 | 0.13 million |
| Campus Martius | 4.6 ms | 5.0 ms | 5.4 ms | 6.3 ms | 1.8 ms | 170 | 0.47 million |
| Candlemere | 4.9 ms | 5.8 ms | 8.7 ms | 11.9 ms | 1.5 ms | 344 | 2.28 million |

These are frames of the town on High with other players who run in circles around the camera.

| Other players | Median | p99 | Main thread | Of that, posing the figures | Draw calls | Triangles |
|---|---|---|---|---|---|---|
| 0 | 7.4 ms | 9.2 ms | 1.6 ms | 0.2 ms | 321 | 1.71 million |
| 25 | 8.4 ms | 10.5 ms | 2.2 ms | 0.5 ms | 392 | 2.31 million |
| 50 | 9.3 ms | 11.7 ms | 2.6 ms | 0.7 ms | 453 | 2.81 million |
| 100 | 10.6 ms | 14.0 ms | 3.2 ms | 1.0 ms | 574 | 3.68 million |
| 200 | 12.6 ms | 15.6 ms | 4.4 ms | 1.4 ms | 808 | 5.18 million |

- A row is the fastest of seven runs. The bench draws into a hidden window, and macOS lowered the clocks of the
  processor and the GPU for stretches of some runs, in which both took two to four times as long.
- The Crypt needs so little that the clocks often stay low. Its median on High was between 1.4 and 5.7 ms in the seven
  runs.
- Another player adds 26 µs to a frame, 14 µs of them on the main thread.
- Walls, leaves and street furniture between the camera and the player thin out, as they do in the game. That is part
  of these numbers and takes about 0.3 ms in the town.

## Loading a land

`nanommo_client_bench lands` builds each land as the client does behind the loading screen. These are from the
desktop, the fastest of five runs.

| | Meadows | Ashlands | Crypt | Campus Martius | Candlemere |
|---|---|---|---|---|---|
| The terrain from its seed | 22 ms | 13 ms | 7 ms | 21 ms | 15 ms |
| The scene, up to the buffers on the GPU | 808 ms | 143 ms | 322 ms | 133 ms | 863 ms |
| Vertices on the GPU | 326 MB | 51 MB | 175 MB | 72 MB | 422 MB |
| The most in RAM while it's built | 334 MB | 70 MB | 157 MB | 54 MB | 329 MB |

- The ground, the trees, the rocks and the houses take half of the time in the Meadows, and the castle 43% of the
  time in Candlemere. [What a land costs the client](benchmarking.md#what-a-land-costs-the-client) has all parts.
- The normals of large meshes and the light of lamps and of the rooms in a castle are worked out on up to eight
  threads. A browser does this work on one.

## In a browser

`tools/bench/web.mjs` plays the [web build](web.md) offline in a browser on the desktop. It serves the page from the
same machine, which leaves out the download. Chrome is the one installed there, and Firefox and WebKit, the engine of
Safari, are the builds that Playwright tests with.

| Median of five visits | The loading screen, first visit | The town, first visit | The loading screen, later | The town, later |
|---|---|---|---|---|
| Chrome 159 | 0.92 s | 4.79 s | 0.48 s | 3.22 s |
| Firefox 162 | 2.53 s | 7.22 s | 0.66 s | 3.49 s |
| WebKit 27.2 | 0.75 s | 5.00 s | 0.32 s | 2.83 s |

On a first visit the GPU driver has yet to compile the shaders, and on later ones it knows them. The town counts from
its first frame, with which the loading screen begins to clear.

These are the frames of ten seconds in the town at 1920×1080, with the camera turning.

| Browser | Quality | Frames a second | Between two frames, p99 | Main thread | Main thread, p99 |
|---|---|---|---|---|---|
| Chrome | Low | 60.0 | 16.8 ms | 4.0 ms | 5.0 ms |
| Chrome | Medium | 60.0 | 16.8 ms | 3.8 ms | 5.1 ms |
| Chrome | High | 60.0 | 16.8 ms | 3.2 ms | 4.5 ms |
| Firefox | Low | 57.9 | 18.4 ms | 6 ms | 11 ms |
| Firefox | Medium | 59.7 | 18.3 ms | 6 ms | 12 ms |
| Firefox | High | 60.0 | 18.3 ms | 8 ms | 14 ms |
| WebKit | Low | 57.9 | 24 ms | 3 ms | 4 ms |
| WebKit | Medium | 60.7 | 22 ms | 4 ms | 4 ms |
| WebKit | High | 60.2 | 21 ms | 4 ms | 5 ms |

- The client draws at most 60 frames a second, which leaves about 12 ms of a frame free on the main thread in Chrome
  and WebKit, and 9 ms in Firefox. The quality changes the work of the GPU, whose time a browser keeps from a page.
- Firefox and WebKit give a page the time in whole milliseconds.
- The WebAssembly heap has 430 MB after the Meadows are built, and keeps that size ([Memory](web.md#memory)).

## Repeating the measurements

| Section | Command |
|---|---|
| A hosted world | `ssh <server> python3 - 900 < tools/bench/sample.py` |
| A crowd in one field | `./build/bin/nanommo_network_bench data crowds` |
| Players with connections | `docker compose up -d --build`, then `tools/bench/load.sh 100 10` |
| Frames | `./build/bin/nanommo_client_bench` |
| Loading a land | `./build/bin/nanommo_client_bench lands` |
| In a browser | `npm ci --prefix tools/accessibility`, then `node tools/bench/web.mjs build-web/bin`, with `firefox` or `webkit` after it for the others |

The 1,000 divided players take these commands, with the stack running. The guilds go to war once their leaders have
earned the 500 aurei that founding one costs.

```bash
docker compose up -d campus && scripts/campus.sh Ember 30
bots() { docker compose run -d --rm bots login server "$@"; }
bots 400 40 1 udp campus
bots 100 20 401 udp war
bots 500 30 501
tools/bench/sample.py 180
```

Close other programs first, and build with `cmake --preset release && cmake --build --preset release`. The
benches of the crowd and the frames move their clocks by fixed steps, which makes two runs of the same code do the
same work.
