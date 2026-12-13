# Benchmarking and profiling

`tools/bench/load.sh` measures how the server copes as players arrive. With the stack from
`compose.yaml` running, it adds bots in steps, 250 at a time by default, and after each step it asks
Prometheus about the last 25 seconds. It reports the players online, the ticks the server managed
each second, the tick's p50 and p99, the megabytes it sent each second and the p99 of saving the
players. For the monsters, it reports their mean time in a tick in microseconds (`monsters_us`) and
how many thought in each (`monsters_thinking`). For the worlds, it reports the mean time a tick took
to put them together and send them (`broadcast_ms`) and the part of that spent finding what each
client has already (`delta_ms`), both in milliseconds. For each client's world, it reports its mean
bytes a tick (`world_bytes`) and its p99 (`world_p99_bytes`), the kilobytes of worlds a second each
player gets (`client_kb_per_second`), and the share of the players and monsters in them that the
budget held back (`held_percent`). It needs `curl` and `jq`.

```bash
docker compose up -d --build
mkdir -p tools/bench/results
tools/bench/load.sh 250 10 > tools/bench/results/before.json
```

With `campus` after the steps, its bots go to Ember's Campus Martius, which has to be open, and
fight there, and it measures Campus Martius alone, by its `campus="1"`. Each step waits for its bots
to swear at their heralds and march in, two minutes at most, and it reports the field's mean time a
tick in microseconds (`field_us`), and the kills, the standards taken and the towers taken a minute
(`kills_per_minute`, `captures_per_minute` and `towers_per_minute`), which are none outside it.

```bash
scripts/campus.sh Ember 30
tools/bench/load.sh 100 3 campus > tools/bench/results/campus.json
```

The server keeps up while it manages 20 ticks a second. Once a tick takes longer than its 50
milliseconds, the next one starts late, and the world runs slower than real time. The numbers depend
on the machine, so compare runs on one machine, with nothing else busy.

To see where the time goes, `compose.profile.yaml` runs the server from the `profile` image instead,
which has the server built with Tracy's client, next to perf and Brendan Gregg's flame graph
scripts. perf needs two capabilities in the container, `PERFMON` to sample the server and the
kernel, and `SYSLOG` to read the kernel's symbols. Everything is built with frame pointers, so perf
can walk the stacks.

```bash
export COMPOSE_FILE=compose.yaml:compose.profile.yaml
docker compose up -d --build server
BOTS=1250 RAMP=60 docker compose up -d bots
docker compose exec server profile.sh before 10
```

`COMPOSE_FILE` makes each compose command in that shell read both files, the override after the
base. Without it, `docker compose up -d bots` would start the server from `compose.yaml` again.

That samples the server for ten seconds and writes `profile/before.svg`, a flame graph to open in a
browser, along with the collapsed stacks it's drawn from.

[Pyroscope](https://github.com/grafana/pyroscope), Grafana's store for profiles, keeps the servers'
profiles all the time, the way Prometheus keeps their metrics, so there's no image to swap and no
moment to catch. Alloy samples the processes of our servers' containers from the kernel, with eBPF,
and sends Pyroscope what was running, as stacks, each fifteen seconds, with C++'s names demangled
(`monitoring/config.alloy`). The servers' code doesn't change. Loading the program into the kernel,
and reading the other containers' processes, takes privileges, so Alloy runs privileged, in the
host's process namespace; on a Mac, the kernel is Docker's Linux VM's. Grafana has Pyroscope as a
data source, and the server dashboard ends on a flame graph of where the worlds spend their CPU over
its time range, under their metrics and logs. Pyroscope's own page is at http://localhost:4040.

When the bots run on the same machine as the server, part of what the flame graph shows is the bots'
cost. When the server sends a datagram over Docker's network, the kernel delivers it to the bot's
socket in the server's own system call, under `udp_sendmsg`. Players on other machines cost the
server only the sending.

[Tracy](https://github.com/wolfpld/tracy) shows each tick as a frame, with a zone for each part
of it. Those are the inputs, the wars' and Campus Martius's hours, the copies' step with the
monsters' part of it, saving, the leases, the worlds, the events, and the chat, bags, quests,
guilds, trades and duels. Within the worlds there's a zone for each copy's serializing and views,
and for each client one for `Delta`, which finds what it has already and what goes under its
budget, with one for `budget` in it, where the most owed are put first, one for `split`, which cuts
its world into datagrams, and one for `send`. Between the ticks, each message a client sends is a
zone too. Tracy's client is in the profile image only, and records nothing until the profiler
connects. The profiler has to be the release the server is built with, 0.15.0. On a Mac, install it
with `brew install tracy` and connect to `localhost`, port 8086. Tracy's own `capture` and
`csvexport`, built from its source, record from the command line and read each zone's times out as
a table.

The broadcast used to serialize the whole world once for each client, so its work grew with the square
of the players. Now it serializes each player and monster once a tick, and the sessions write those
bytes, followed by each client's own id. Most of the tick goes on the kernel sending the bytes, packet
by packet, which is why each player gets what's near them, and no more (see
[What each player gets](networking.md#what-each-player-gets)).

## What the monsters cost

Each world times its monsters in each tick, on the clock on the wall, and counts those that
thought (`Thinking`, in `server/world.h`), for Prometheus. Episode 101 measured them on the Apple
M4 Pro, with the bots on the same machine, and the servers the bots need and Prometheus alone
running. The runs compare the monsters before, when each thought each tick and looked at each player
in its land, with after, when the monsters far from the players think once a second and each looks
for players in the cells round it
([decision 51](decisions/0051-monsters-think-once-a-second-far-from-every-player-and-look-for-players-in-the-cells-round-them.md)).

| Bots | Monsters that think in a tick | Their time in a tick | Their share of the tick | The tick (mean) |
|---|---|---|---|---|
| 10, spread over the island | 242 → 93 | 84 → 96 µs | 6.0% → 6.9% | 1.4 → 1.4 ms |
| 100 at war in the middle of the Meadows, three runs of each | 845 → 211 | 315 → 220 µs | 5.1% → 3.4% | 6.2 → 6.5 ms |
| 400, spread (`load.sh 100 12`), the most at 20 ticks a second | 444 → 152 | 247 → 149 µs | 0.7% → 0.5% | 34.1 → 28.1 ms |
| 1,200, spread, at 2.5 ticks a second | 3,077 → 630 | 1.58 → 0.81 ms | 0.5% → 0.2% | 343 → 365 ms |

- Each change does a part. Thinking less alone, measured the same way earlier that day, took the
  war's monsters from 326 µs a tick to 241, and left 400 spread bots' at 241, from 214: the monsters
  that slept were the cheap ones, in lands with one player or none, and those near the players each
  still looked at every player in the land. Looking only in the cells round it took those to 149.
- Apart from the network, with players standing in the Meadows, the monsters' time in a tick, before,
  thinking less, and both: 100 players within 20 metres of the middle, 54, 26 and 18 µs, and 400,
  200, 92 and 56. Spread within 170 metres, 100 players, 56, 75 and 45 µs, 400, 197, 231 and 100,
  and 1,000, 683, 744 and 187. Finding which cells are watched (`Watched`) takes 20 to 50 µs with
  the players spread over many cells.
- With 10 bots, the monsters cost what they did, since a monster that rests costs next to nothing,
  and ten players are few to look at.
- The tick's mean didn't get faster. With 100 at war it was 0.1 to 0.5 ms higher after, in each of
  three pairs of runs, one of them started after three idle minutes, while the monsters took 0.1 ms
  less. The bots never play quite the same way twice, and the more of them wander into a Crypt copy
  of their own, the lighter the war in the Meadows. With 400 spread it was 6 ms lower. Neither is
  the monsters'.
- The server kept its 20 ticks a second up to 400 bots, before and after, and fell behind from 500.
  Each 100 bots took a core of their own.

## What finding what each client has costs

Each world times putting the worlds together and sending them in each tick, and the part of that
spent finding what each client has already, for Prometheus and `load.sh`. Episode 102 measured them
the way episode 101 measured the monsters, on the same Mac. The first number in each column is
episode 101's code, where the server looked for each player and monster in every world since the
one the client has. The second has the server's change alone, one lookup a piece with
`Remembered`. The third has the bots' change too, where they stopped copying the whole world they
had for each datagram.

| Bots | Ticks a second | The tick (mean) | The worlds in a tick | Finding what each client has | Sent a second |
|---|---|---|---|---|---|
| 100 at war in the middle of the Meadows | 20 → 20 → 20 | 6.4 → 3.6 → 4.4 ms | 4.8 → 2.0 → 2.3 ms | 3.0 → 0.39 → 0.47 ms | 2.0 → 2.0 → 1.9 MB |
| 400, spread (`load.sh 100 12`) | 20 → 20 → 20 | 35 → 11 → 17 ms | 31 → 7.9 → 13 ms | 20 → 0.96 → 1.4 ms | 58 → 37 → 69 MB |
| 800, spread | 6.5 → 17.6 → 20 | 139 → 49 → 34 ms | 125 → 38 → 26 ms | 86 → 3.9 → 3.3 ms | 61 → 178 → 134 MB |
| 1,200, spread | 2.6 → 6.0 → 12.3 | 328 → 136 → 70 ms | 299 → 110 → 56 ms | 172 → 11 → 6.6 ms | 79 → 119 → 186 MB |

- The server kept its 20 ticks a second to 400 bots with episode 101's code, to 700 with its own
  change, and to 900 with both. Episodes 20 and 46 measured it to 1,200, before the delta worlds of
  episode 70.
- The bots, on the same machine, fell behind as the players grew, and a bot behind says it has an
  older world, which made the server look further back for each piece. With their change, a bot
  keeps up, and the server sends less at 800 bots than with its change alone.
- At 400 the tick was higher with both changes than with the server's alone, and the server sent
  69 MB a second where it sent 37. Two runs of episode 101's code differed by more at 400, 31 and
  47 ms, though another job shared the Mac in one of them.
- In Tracy, at 1,200 bots with both changes, sending the datagrams takes 39 ms of a 72 ms tick, and
  finding what each client has 6.6 ms of it.
- Each version from episode 46 to this one, built and run the way its own compose file does it and
  loaded to 600 bots, had a mean tick at 400 bots of 9.6 ms at episode 46, 12 at episode 69, 29 at
  episode 70's delta worlds, 21 at the end of episode 70, 21 to 22 at episodes 82, 83 and 90, and
  24 at episode 101. With this episode's server change it's 14, and with both 16.

## What the budget saves

Each world measures each client's world in each tick, and counts the players and monsters in them
by how each went, for Prometheus and `load.sh`. Episode 103 measured them the way episodes 101 and
102 measured theirs, on the same Mac. The first number in each column is episode 102's code, where
each client got everything near it that had changed, whole. The second has each client's world
under its budget, 2,400 bytes of players and monsters whole a tick, the most owed first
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

- With 500 bots, each client gets 63 KB a second, where it got 170. Decision 17 measured 94 at 500
  in episode 20, counting everything sent, before each client's world was its own. Counted the same
  way, it's 63 now, as a world is nearly all of it.
- A world with 1,200 bots is 3.2 KB a tick, where it was 11.9, three datagrams or four where it was
  ten or more, and the server sends 61 MB a second, where it sent 177.
- At 1,200 the server manages 15.6 ticks a second, where it managed 12.4, and the tick's p99 is 75
  ms, where it was 192. From 400 bots up, the p99 is lower at each step but 1,000's, where it's 73.2
  ms against 71.9.
- It keeps its 20 ticks a second up to 900 bots, before and after, as choosing what goes costs
  nearly what sending the rest would have. Finding what each client has, with the budget's choice
  in it, takes 22 ms of the tick at 1,200, where it took 6.5.
- In Tracy, at 1,200 bots, sending the datagrams takes 16 ms of a 60 ms tick, where it took 31, and
  splitting the worlds into them 2.3, where it took 5.3. `Delta` takes 23 ms, where it took 5.5, and
  6.1 of them are `budget`, ordering what's owed by its priority. The rest goes on each piece before
  that, its priority and whether its name's due, and on those held back after it.
- With 10 bots nothing's held back, and nothing changes. With 100, at war or spread, the budget
  holds back under 1% and 8% of the players and monsters, and the tick is 0.6 ms higher, nearly all
  of it in choosing what goes, which costs more than it saves while most of each world still goes.
## What Campus Martius's field costs

Episodes 104 and 105 measured Campus Martius with its bots fighting there, on the same Mac, with the
bots on the same machine, each build on a fresh stack, with `load.sh 100 3 campus`, a third of the
bots to each faction, marching in from Ember by their heralds. The first number in each column is
episode 103's game, with episode 104's metrics, where the bots fight each other in the middle of the
field. The second has episode 104's four standards, their wardens and guardians, and episode 105's
bots that go for them, one in two of them fighting a rival who comes near first. The tick's mean is
from Prometheus's series over the last 25 seconds the field had each step's players.

| Bots in Campus Martius | Ticks a second | The tick (mean) | Its p50 | The field a tick | Each client's world a second | Held back | Kills a minute | Standards taken a minute |
|---|---|---|---|---|---|---|---|---|
| 100 | 20 → 20 | 3.76 → 4.01 ms | 3.8 → 4.0 ms | none → 17 µs | 27 → 29 KB | 1.4% → 1.4% | 120 → 87 | none → 0 |
| 200 | 20 → 20 | 6.29 → 7.05 ms | 7.0 → 7.4 ms | none → 37 µs | 50 → 61 KB | 6.2% → 21.6% | 240 → 98 | none → 2.7 |
| 300 | 20 → 20 | 10.56 → 11.04 ms | 13.4 → 14.1 ms | none → 49 µs | 63 → 66 KB | 20.7% → 32.6% | 313 → 134 | none → 2.7 |

- The field's systems, the four bosses thinking, the blows on them and who holds each standard,
  take 49 microseconds a tick with 300 bots, under half a percent of it, and grow with the players
  round the bosses, as each boss looks at those in its cell and the eight round it.
- The tick is 0.5 ms higher at 300, and 0.8 ms at 200, with the players in four crowds at the
  standards rather than one in the middle, which puts more of them in each other's views, so each
  client's world is bigger and, from 200 bots, the budget holds back more. The server keeps its 20
  ticks a second at each step, and the tick's p99 falls in the same buckets of its histogram as
  before, to 10 ms with 200 bots and to 20 with 300.
- Seven standards changed hands in the after's three steps, four from their wardens and three from
  a guardian, so the whole of a standard's life ran, guardians rising and falling with the bots
  round them. Over half the kills went with 200 and 300 bots, and over a quarter with 100, as half
  the bots go for the bosses rather than for each other.

Episode 106 measured it again, the same way, the first number in each column episode 105's game and
the second with the towers by each base, the score, and the bots that storm the nearest rival tower
once their faction holds two standards.

| Bots in Campus Martius | Ticks a second | The tick (mean) | Its p50 | The field a tick | Each client's world a second | Held back | Kills a minute | Towers taken a minute |
|---|---|---|---|---|---|---|---|---|
| 100 | 20 → 20 | 3.63 → 4.09 ms | 3.6 → 4.2 ms | 18 → 17 µs | 31 → 34 KB | 1.5% → 1.5% | 85 → 70 | none → 0 |
| 200 | 20 → 20 | 6.50 → 7.32 ms | 7.2 → 7.5 ms | 33 → 31 µs | 61 → 64 KB | 18.4% → 18.8% | 123 → 123 | none → 0 |
| 300 | 20 → 20 | 11.31 → 11.39 ms | 14.6 → 14.7 ms | 50 → 37 µs | 66 → 69 KB | 31.3% → 26.5% | 216 → 232 | none → 2.6 |

- The nine towers and their mending add little to the field. With 300 bots it takes 37
  microseconds a tick, under half a percent of the tick, where it took 50 before, as the field's
  time grows with the players round its bosses, and some of the bots were at the towers instead.
- The tick is 0.1 ms higher at 300 bots, and 0.8 ms at 200, and the server keeps its 20 ticks a
  second at each step. Each client's world is a little bigger, with nine more units in the field's
  views. The budget held back about as much at 200 bots and less at 300, which moves with where the
  crowds happen to be in a run of three minutes.
- Three towers fell in the after's three steps, two to Victoria and one to Concordia, once a
  faction held two standards and its bots went for the bases. Five standards changed hands in the
  before's run, and four in the after's.

## Chaos experiments

`tools/bench/chaos.sh` breaks one thing on purpose, while bots play, and reports what the game did.
[Reliability](reliability.md) has what that says about the objectives, and what each experiment
found. Run it with the stack from `compose.yaml` running, the monitoring included.

```bash
docker compose up -d --build login server frost saver prometheus loki tempo alloy grafana alertmanager mailpit
mkdir -p tools/bench/results
tools/bench/chaos.sh redis-pause 5 > tools/bench/results/redis-pause.json
```

It starts `BOTS` bots, 100 by default, arriving over `RAMP` seconds, 30, and waits until the game's
steady, which is when both worlds run 20 ticks a second, the bots' newest worlds are under 200
milliseconds old, all of them are in, no item has a copy, and the saver's last good flush is under
15 seconds old. Then it puts the fault in, while `PROBES` more bots, 10, log in, as players keep
coming, takes it out after the seconds given, and waits until the game's steady again, up to three
minutes. The report has the following, for the window from the fault to fifteen seconds after that,
by when Prometheus has read each service again, even one that was frozen.

- `ticks`, which has, by world, the ticks it owed, 20 a second, ran, ran within 50 milliseconds,
  missed (owed but not on time) and ran late, from Prometheus's samples and their timestamps;
- `players_dropped`, by world; the bots' world's age, at its 99th percentile, at its worst;
  the fewest bots connected, and how many were after;
- `logins` as the login server counted them, by result, with those over five seconds, or null
  when Prometheus couldn't read the login server at either end, and `bot_logins` as the bots did;
- how far behind the saver got, the most items held twice, the spans dropped, the lines on standard
  error by service, in the window and in as long before it, and the alerts that fired or were
  pending;
- the traces Tempo kept with an error, and the slowest, with their ids, which open in Grafana's
  Explore, or at http://localhost:3200/api/traces/<id>;
- `recovered_after_s`, from taking the fault out to steady again, and a timeline, every two
  seconds, of each world's ticks a second, the bots' world's age and the bots connected.

These are the experiments, and how long each fault lasts by default.

| Experiment | Fault | Seconds |
|---|---|---|
| `redis-pause` | Redis hangs, as `docker pause` freezes its container | 5 |
| `redis-down` | Redis stops, and starts again | 7 |
| `mysql-pause` | MySQL hangs | 15 |
| `mysql-slow` | MySQL answers `DELAY` milliseconds late, 50, through netem in its network | 60 |
| `saver-kill` | MySQL hangs, the bots leave, and the saver's killed as it waits with them; the report counts the bots whose rows in MySQL differ from Redis, `stale_in_mysql` | 8 |
| `war-replay` | The bots go to war, in two guilds, for a minute; MySQL answers `DELAY` milliseconds late, 200; the bots leave; and Redis hangs once the saver has taken a batch with kills, before it can take them out of the stream. The report has `war_kills`, with the kills the worlds counted in the run, and what the wars' scores came to | 10 |
| `login-pause` | The login server hangs | 20 |
| `consul-down` | Consul stops, and starts again | 30 |
| `telemetry-pause` | Alloy hangs, so no logs or spans get through | 60 |

`KEEP_BOTS=1` leaves the bots running for the next experiment, which saves their ramp. Each run marks
itself on the reliability dashboard, http://localhost:3000/d/nanommo-reliability, as an annotation.

It refuses a stack started with `compose.prod.yaml`, which `.env` names on a server, and Docker on
another machine, `DOCKER_HOST`, as production is never where we break things on purpose. A fault
takes itself out as the script ends, however it ends, and should the script be killed, a backstop
takes it out a little after it should have ended. `tools/bench/chaos.sh restore` puts back
whatever's left, whether paused containers, a delay, stopped services, a killed run's backstops, or
the bots.
