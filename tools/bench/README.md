# Bench

Scripts that measure the stack from `compose.yaml`, and benchmarks that run without it.

## Scripts

`load.sh`, `loss.sh` and `chaos.sh` start bots, read the results from Prometheus and print JSON. They
need `curl` and `jq`. `sample.py` needs Python 3 and Docker, and `web.mjs` needs Node.js, Chrome and
`npm ci --prefix tools/accessibility`. Both print Markdown tables. The other browsers of `web.mjs` come with
`npx --prefix tools/accessibility playwright-core install firefox webkit`.

| Script | Arguments | What it does |
|---|---|---|
| `load.sh` | `[bots a step] [steps] [campus]`, 250 and 8 by default | Adds bots in steps, and reports tick time, bandwidth and save time after each |
| `loss.sh` | `[tcp or udp] [bots]`, `tcp` and 200 by default | Raises packet loss from 0 to 10% with 50 ms of delay, and reports how old the bots' worlds are |
| `chaos.sh` | `<experiment> [seconds]`, or `restore` | Puts in a fault, such as a Redis that hangs, and reports the recovery |
| `netem.sh` | `[delay in ms] [loss in %]`, 50 and 0 by default | Delays and drops the server's packets, from the `netem` service |
| `profile.sh` | `[name] [seconds]`, `server` and 10 by default | Samples the server with perf and draws a flame graph, inside the `profile` image |
| `sample.py` | `[seconds] [compose project]`, 60 and `nanommo` by default | Reads the CPU, memory, network and ticks of a running stack twice and prints the difference, without Prometheus |
| `web.mjs` | `<folder of the web build> [chrome, firefox or webkit]`, `chrome` by default | Opens the browser client offline, and times the way to the loading screen and to the town, and ten seconds of frames on each quality |

```bash
docker compose up -d --build
mkdir -p tools/bench/results
tools/bench/load.sh 250 10 > tools/bench/results/load.json
tools/bench/loss.sh udp > tools/bench/results/udp.json
tools/bench/chaos.sh redis-pause 5 > tools/bench/results/redis-pause.json
docker compose run --rm netem 50 5   # 50 ms and 5%, and 0 0 undoes it
node tools/bench/web.mjs build-web/bin
```

## Programs

| Program | Arguments | What it measures |
|---|---|---|
| `nanommo_client_bench`, in `client/` | `[frames] [seed]`, 480 and 1 by default | The client's frame time, draw calls and triangles in each land and with a crowd in the town, in a hidden window |
| `nanommo_client_bench lands` | `[runs] [seed]`, 5 and 1 by default | The time and memory that each land takes in the client, in a hidden window |
| `nanommo_network_bench`, in `network/` | `<content> [walkers] [seconds]`, 106 and 30 by default | Bandwidth and smoothness for a crowd, with the server's and the client's network code over a simulated link |
| `nanommo_network_bench <content> crowds` | `[seconds]`, 15 by default | The server's time and bandwidth for 50 to 1,000 players in one field |
| `nanommo_spiders_bench`, in `spiders/` | `[spiders]`, 16 by default | CPU time a frame of the client's spiders |

```bash
cmake --preset release
cmake --build --preset release --target nanommo_client_bench nanommo_network_bench nanommo_spiders_bench
./build/bin/nanommo_client_bench
./build/bin/nanommo_client_bench lands
./build/bin/nanommo_network_bench data 106 30
./build/bin/nanommo_network_bench data crowds
./build/bin/nanommo_spiders_bench 16
```

[Benchmarking and profiling](../../docs/benchmarking.md) has the fields of the reports, the chaos
experiments, the profile setup and past results. [Networking](../../docs/networking.md) covers packet
loss and [Spiders](../../docs/ai/spiders.md) the spiders.
