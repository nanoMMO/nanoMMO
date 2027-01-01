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
| 50 | 0.20 ms | 0.29 ms | 0.49 ms | 0.65 ms | 10 KB |
| 100 | 0.45 ms | 0.56 ms | 1.42 ms | 5.23 ms | 17 KB |
| 200 | 1.57 ms | 2.40 ms | 4.25 ms | 16.0 ms | 33 KB |
| 400 | 6.52 ms | 7.46 ms | 13.4 ms | 35.3 ms | 56 KB |
| 600 | 14.5 ms | 16.7 ms | 26.6 ms | 49.8 ms | 64 KB |
| 800 | 25.0 ms | 28.3 ms | 47.0 ms | 98.9 ms | 73 KB |
| 1,000 | 37.7 ms | 42.5 ms | 67.2 ms | 96.0 ms | 79 KB |

- Choosing what each client gets takes 89% of the tick at 1,000 players, since each of them is compared with the
  others near them. The step of the world takes 1.0 ms of the 37.7.
- The budget of 2,400 bytes a tick for whole players and monsters
  ([Networking](networking.md#a-budget-for-each-client)) flattens what a player gets from 400 players on.
- The server ran the bench beside the live game, on a vCPU that shares its core with the other one. Its p99 has the
  interruptions by the game in it, and a row is the better one of two runs.

## Players with connections

TODO load.sh

## Frames

TODO nanommo_client_bench

## Loading a land

`nanommo_client_bench lands` builds each land as the client does behind the loading screen. These are from the
desktop, the fastest of three runs beside a running game.

| | Meadows | Ashlands | Crypt | Campus Martius | Candlemere |
|---|---|---|---|---|---|
| The terrain from its seed | 23 ms | 13 ms | 8 ms | 18 ms | 16 ms |
| The scene, up to the buffers on the GPU | 1,075 ms | 170 ms | 362 ms | 208 ms | 1,064 ms |
| Vertices on the GPU | 326 MB | 51 MB | 175 MB | 72 MB | 422 MB |
| The most in RAM while it's built | 472 MB | 71 MB | 175 MB | 54 MB | 387 MB |

- The ground, the trees, the rocks and the houses take half of the time in the Meadows, and the castle 45% of the
  time in Candlemere. [What a land costs the client](benchmarking.md#what-a-land-costs-the-client) has all parts.
- The normals of large meshes and the light of lamps and of the rooms in a castle are worked out on up to eight
  threads. A browser does this work on one.

## Repeating the measurements

| Section | Command |
|---|---|
| A hosted world | `ssh <server> python3 - 900 < tools/bench/sample.py` |
| A crowd in one field | `./build/bin/nanommo_network_bench data crowds` |
| Players with connections | `docker compose up -d --build`, then `tools/bench/load.sh 100 10` |
| Frames | `./build/bin/nanommo_client_bench` |
| Loading a land | `./build/bin/nanommo_client_bench lands 3` |

Close other programs first, and build with `cmake --preset release && cmake --build --preset release`. The
benches of the crowd and the frames move their clocks by fixed steps, which makes two runs of the same code do the
same work.
