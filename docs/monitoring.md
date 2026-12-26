# Monitoring, logs, traces and analytics

## Monitoring and load

The servers expose Prometheus metrics, from which the objectives in [Reliability](reliability.md)
are made.

| Process | Port | Prometheus finds it by |
|---|---|---|
| World | 9464, http://localhost:9464/metrics | Consul, its name as the `world` label, plus `campus="1"` on a Campus Martius ([Worlds](worlds.md#campus-martius)) |
| Bots | 9465 | Docker DNS, `bots` |
| Saver | 9466 | `saver` |
| Login server | 9467 | `login` |

| Metric | Labels | Measures |
|---|---|---|
| `nanommo_players_online` | `land` | Players online |
| `nanommo_monsters` | `land` | Living monsters, all of which have an AI |
| `nanommo_tick_duration_seconds` | | The tick (histogram) |
| `nanommo_monsters_thinking`, `nanommo_monsters_duration_seconds` | | Monsters that thought in the last tick, and their time a tick |
| `nanommo_broadcast_duration_seconds` | | Putting the worlds together and sending them, a tick |
| `nanommo_delta_duration_seconds` | | The part of that finding what each client has already |
| `nanommo_world_bytes` | | Each client's world a tick, its datagrams with the client's own part (histogram) |
| `nanommo_world_pieces_total` | `how` | Players and monsters in the clients' worlds, sent `whole`, sent as a place alone when they `moved`, `still` as the client has them, or `held` back by the budget |
| `nanommo_save_duration_seconds` | | Saving players, a tick |
| `nanommo_storage_duration_seconds` | | From asking the storage thread for a login or a MySQL change to its answer, with the wait in its queue |
| `nanommo_bytes_sent_total`, `nanommo_messages_received_total` | | Bytes sent, messages received |
| `nanommo_chat_lines_total` | `result` | Chat lines, said, whispered, nearby, rolled or refused |
| `nanommo_stories_total`, `nanommo_story_duration_seconds` | `result` | Stories asked for, told, refused or failed, and their time |
| `nanommo_players_dropped_total` | `why` | Players dropped unsaved |
| `nanommo_war_kills_total` | | War kills handed to the saver, which the MySQL war scores should add up to |
| `nanommo_battle_kills_total`, `nanommo_captures_total`, `nanommo_towers_taken_total` | `faction` | Campus Martius kills, standards and towers taken, from zero at its start |
| `nanommo_field_duration_seconds` | | Campus Martius bosses and towers, a tick |
| `nanommo_bot_world_age_seconds` | `transport` | Bots. Age of the world on a player's screen |
| `nanommo_bot_login_duration_seconds` | `result` | Bots. Logins, timeouts included |
| `nanommo_duplicate_items` | | Saver. Serials that more than one item in MySQL has after its last flush, zero unless an item was copied ([Saving players](saving.md)) |
| `nanommo_saver_flushed_timestamp_seconds`, `nanommo_unsaved_players` | | Saver. End of the last good flush, players waiting for the next |
| `nanommo_login_duration_seconds` | `result` | Login server. Time to answer, `ok`, `refused` or `failed` |
| `nanommo_login_limited_total` | `per` | Login server. Logins and new accounts turned away for too many tries, per `address` or per `account` ([Accounts](accounts.md)) |
| `nanommo_clients_stalled_total` | | Clients let go once over a megabyte waited to be sent to them ([Networking](networking.md#a-client-that-stops-reading)) |

`compose.yaml` starts the servers, MySQL and Redis with Prometheus, scraping the worlds at a 2 s
interval, and Grafana, provisioned from `monitoring/`. The server dashboard sums a world's instances
and its Campus Martius, and plots tick p50 and p99 beside the mean time of the monsters, the worlds
and the delta, client worlds a tick, pieces a second by `how`, and the Campus Martius counts by
faction with its field time.

```bash
docker compose up -d --build
```

Prometheus scrapes MySQL as well, through the MySQL server exporter (`mysqld-exporter`, job
`nanommo-mysql`), and the nanoMMO MySQL dashboard plots its connections, buffer pool hit rate,
queries a second by command and slow queries a minute. It probes the website's health check,
`http://web:8080/up`, through the blackbox exporter (`blackbox-exporter`, job `nanommo-uptime`), and
the nanoMMO website dashboard shows whether it is up and the check's time by phase.

| Service | URL |
|---|---|
| Grafana, on the nanoMMO server dashboard | http://localhost:3000 |
| Prometheus | http://localhost:9090 |
| Pyroscope ([Benchmarking and profiling](benchmarking.md)) | http://localhost:4040 |

`nanommo_bot` plays like a player, which makes the servers count, save and send as they would for
players.

Bots log in as bot1, bot2 and up, creating the account the first time. A bot that loses its world
logs in again after a wait doubling from 1 s to 30 s per failed try, plus a random part, at five
logins a second at most.

| Argument | Meaning |
|---|---|
| 1, 2 | Login server host, game server host |
| 3, 4 | Bots, seconds to spread their arrival over |
| 5 | Number of the first bot, for several swarms on one server |
| 6 | `udp` (default) or `tcp` for the worlds |
| 7 | `war`, `campus` or `town` |
| 8 | With `town`, the file of names |

With `war`, odd bots are in Red and even ones in Blue, whose first bots found the guilds, declare war
and invite the rest. A bot waits at its camp, in lines of five 8 m west (Red) or east (Blue) of the
spawn, until its side is all in or 90 s after joining, then targets the nearest enemy in sight before
monsters and quests (`tools/bot/war.h`).

With `campus`, sworn bots ask their herald to go while Campus Martius has over a minute left, and
follow the `Move` there and back as for a handover (`tools/bot/campus.h`). There they pick targets
in this order.

- One bot in two by number fights a rival within 6 m first.
- The rest go for one of the three closest standards that others hold, chosen by bot number to spread
  the faction, and attack its boss.
- Once their faction holds two standards, all of its bots storm the base with the fewest towers left, since
  a tower outlasts bots that come in ones and twos.
- On the way they fight rivals within 25 m.

With `town`, one bot logs in per name in the file, 2 s apart, whatever the third and fourth
arguments say, as that name under an account of `v` and a hash of the name, with a build, skin and
hair from the same hash. The bots stroll round the first land's town, and names added to the file
come in after the rest. They take the lines added to `commands.txt` beside the file after the swarm
starts, each `<name> <command> [<word>]`, which the watcher of a stream's chat writes
(`tools/bot/main.cc`).

- Bots follow the player that `NANOMMO_TOWN_FOLLOW` names from their login, in a loose crowd of
  groups of two to four, a few who stand alone and a few who sit at the edge (`SeatOf`,
  `tools/bot/crowd.h`). The layout comes from a hash of the bot number, which gives the members of a
  group the same center without a message between them. Members stand about 1.2 m apart, groups at
  least 1.9 m, and the crowd reaches 3.6 m plus 1.55 m times the square root of its size. A group
  whose places are blocked by a wall, a tree or water moves closer or round the player, and a bot
  steps aside where somebody already stands within 0.8 m.
- A bot that stands faces the center of its group, one of its members, the player or, if it is
  alone, somebody near or the view, and picks anew after 7 to 21 s. Since the server faces a player
  where it moves, a turn is a row of steps of a centimeter (`Turning`). Groups shift by up to half a
  meter after 45 to 95 s, and the crowd shows one emote in about 20 s, whatever its size.
- When the player pets a pet with `/pet`, the followers who own one pet theirs too, each after 0.3 to 2 s
  (`Gestures`), sitting ones included. They also do it now and then among their other emotes. A `pet` line
  asks one bot for it, or all of them in the name of the keeper, as in `Skykeeper pet`.
<<<<<<< public/main

  ![The player kneels by a brook under a row of hearts, while the chat tells who else pets their pet](screens/town-pets.webp)

=======
>>>>>>> pr/land-scene
- The crowd stays while the player moves within 4.5 m. Past that, bots set off after 0.1 to 2.5 s,
  each at its own pace between 82% and 100% of the full speed, on a line that bends and sways, and
  walk until they fall 3 to 7 m behind. They take their places again once the player has stood for
  0.3 to 1.8 s. More than 14 m from its place, or blocked on the way, a bot asks the world to walk it
  there, which goes round trees, rocks and walls.
- `NANOMMO_TOWN_FOLLOW_SHARE` is the share of the bots that follow at a time, 0.6 by default. Groups
  take turns, about five and a half minutes with the player and three and a half elsewhere, which
  keeps between 48% and 68% of 25 bots with the player (`Follows`). The others hunt by the lake or in
  the old wood, watch the clockwork figures or the fountain, go from shop to shop or walk the
  streets, at places read from the land (`tools/bot/outing.h`). They then run back to where they last
  saw the player, and count as lost after 50 s. A share of 1 keeps all with the player at all times.
  Bots whose names come in later, and those told to `follow`, stay for four minutes first.
- `NANOMMO_TOWN_FLYERS` is the number of followers that fly with the player, 6 by default and 8 at
  most, while 0 keeps them on the ground (`tools/bot/escort.h`). The places go to the nearest
  followers who own a mount with wings (`FillWing`). They get on once the player sits on such a mount
  outside the town, take off up to 1.5 s after the player, and get off again when the player does.
  The other followers wait below.
- A flyer holds a place 6 to 20 m from the player, beside or ahead, up to 2.6 m higher or lower, and
  sways about it (`StationOf`). The places are at least 6 m to the side of the line from the player
  to the camera. While the player hovers or stands on an island, the flyers circle at 13 to 24 m and
  4.5 m/s, and after 150 s round an island they land.
- Once the player lands, the flyers glide to dry, open ground near them and sink onto it
  (`LandingNear`). A flyer also lands when it has lost its place or the player, who counts as lost
  after 2 s out of sight or past 55 m. One that has been blocked for 1.5 s backs off to the side and
  up, and lands after the fourth time within 12 s of each other. If it finds no way down, it counts
  as lost, and the keeper summons it to the player, which ends the flight.
- With `NANOMMO_TOWN_KEEPER` set, the keeper hands out the mounts (`Swarm::Saddle`), one character at
  a time, to as many as `NANOMMO_TOWN_FLYERS` divided by the share that follows, which is 10 by
  default. It gives itself the first item of `items.txtpb` whose mount has wings, summons the
  character and drops the item, which the character picks up once the world has saved the bag of the
  keeper, and equips. A character with a full bag throws down the item in its last slot first and
  picks it up again afterwards. The characters keep their mounts in the database.
- In a war between two guilds of the town, their members meet on a field at (-85, -70) of the
  Meadows, west of the town (`tools/bot/war.h`). They gather at two camps 30 m apart, where a bot
  moves to another place in the lines after 3 s, and charge at the same moment, for 31 of each 40
  seconds by the clock. Enemies outside the field let each other pass, since both guilds return to life
  in the square.
- The bots of the town join a faction battle through their herald from three minutes before its fight
  (`Calls` in `tools/bot/campus.h`), and fight there like the bots of `campus`.
- While the player fights a monster, the followers fight too, with their swing and, one look in four,
  one of their skills, which the server runs them up to. The first twelve who follow take the monster
  that the player swings at or hits, or after a blow on them the nearest within 6 m of them, and the
  others take the ones within 10 m, or watch. They follow again once it's dead, 20 m from the player,
  or 8 s have passed without a swing, a hit or a blow. `stroll` sends a bot back round the town until
  its next login.
- A bot picks up what it earned as it goes, without a stop. With the keys it walks by, it asks for all
  drops in reach once a second while one of them is its own, and out of a fight it walks to a drop of
  its own within 12 m, once per drop (`tools/bot/gather.h`). It leaves other players' drops.
- `hunt` takes a bot out to quests and fights near the town for two minutes, and `duel` has it
  challenge another viewer's character, picked at random, for a minute. `say` speaks a line from a
  short list, such as `hi` or `gg`, while `skill` uses one of its skills at random, at the monster
  it fights if it fights one, since a skill at one foe with none picked is dropped.
- The game master that `NANOMMO_TOWN_KEEPER` names, whom the servers' `NANOMMO_GAME_MASTERS` has to
  list, logs in first and vanishes. It changes the `weather`, the `time` of day and the `wind` when
  a viewer asks, printing the weather once it changes. The sky belongs to a land, and with
  `NANOMMO_TOWN_FOLLOW` set the keeper joins the followed player with `/summon` before each change.
  A line in its own name, such as `Skykeeper battle 5,15`, opens Campus Martius with 5 minutes of
  lobbies and 15 of fighting, like `/battle 5 15` from a game master.
- `NANOMMO_TOWN_CROWD` names a second file of names, which join after those of the town when the bots
  start.
- With `NANOMMO_TOWN_FOLLOW` set, the keeper swears the characters to the faction of the followed
  player with `/side` as they come in. It summons a follower to their side with `/summon` once the
  follower has lost sight of them for 5 s while alive and out of a hunt, a duel or a turn elsewhere,
  at most once in 20 s per character, which fetches it from another land as well (`Swarm::Gather`).
  Once the player has been out of everybody's sight for a minute, as after a logout, the keeper
  summons those in other lands back to the town, and one character looks for the player every 20 s.
- With `NANOMMO_TOWN_GUILD` set, the keeper founds a guild of that name and leads it, then asks the
  characters in as they come, one a second, as the server lets a player act on guilds once a second,
  and again a minute later while one hasn't joined. The characters say yes to that guild alone, and
  a character already in a guild from outside the town stays there (`Swarm::Enrol`).
- `NANOMMO_TOWN_GUILD` takes several guilds with commas between them, such as
  `PleaseSubscribe I,PleaseSubscribe II`. A character belongs to one of them by a hash of its name, and
  leaves another of the town's for it. The first of its characters to come founds a guild after the
  first, and the keeper swears its members to the next faction after that of the followed player
  (`RivalFaction`). Those members leave the followed player's party as well.
- The leader of a town's guild says yes to a guild that asks it to war. While the war lasts, a
  character goes for the nearest enemy within 18 m and follows again once none is left there
  (`Bot::Stroll`).

```bash
./build/bin/nanommo_bot localhost localhost 100 10
./build/bin/nanommo_bot localhost localhost 100 10 101 tcp
./build/bin/nanommo_bot localhost localhost 100 30 1 udp war
./build/bin/nanommo_bot localhost localhost 60 10 1 udp campus
```

About sixty times a second a bot reads its newest world's age from the time the server stamps on it,
which needs the bots and server on one clock.

In Docker the swarm defaults to 300 bots over two minutes from bot1, set by `BOTS`, `RAMP` and
`BOTS_FIRST`. On macOS a few hundred bots need `ulimit -n 4096` first.
`docker compose --profile load down` stops everything.

```bash
docker compose up -d bots
BOTS=1000 RAMP=60 docker compose up -d bots
```

## Alerts

Prometheus evaluates `monitoring/alerts.yml` at a 5 s interval (30 s for the objectives) and lists
alerts as inactive, pending or firing at http://localhost:9090/alerts.

| Alert | Fires when |
|---|---|
| `WorldFallingBehind` | A world runs under 19 of its 20 ticks a second for a minute |
| `WorldDown` | A world that was a target in the last day has been down for a minute |
| `TicksBurningBudget`, `TicksDrainingBudget`, `LoginsBurningBudget`, `SavesBurningBudget` | An error budget burns fast (page) or steadily (ticket), in the `slos` group ([Reliability](reliability.md#alerts-on-how-fast-a-budget-burns)) |
| `ItemsDuplicated` | `nanommo_duplicate_items` is above zero for a minute |
| `LoginsLimited` | More than 10 logins are turned away in five minutes, per address or per account, for a minute |
| `WebsiteDown` | The website's health check fails, or its probe can't be scraped, for a minute |

- `WorldFallingBehind` sums a world's instances, two of which tick during a handover, and splits
  off its Campus Martius by `campus`, because Ember plus its Campus Martius's 20 would hide Ember
  falling behind.
- A stopped world leaves Consul and its scrapes, which `up == 0` misses. A stuck tick stops the
  heartbeat, Consul drops the world, and `WorldDown` fires. A Campus Martius alerts and spends its
  tick budget apart from its world.
- A serial on two items means a dupe
  ([decision 31](decisions/0031-a-character-is-leased-to-one-instance-at-a-time.md)). The minute lets
  a trade the saver read half of mid-batch become whole at the next flush, 5 s later. The trades
  table records who gave whom each serial.

Alertmanager, http://localhost:9093, emails alerts as they fire and resolve, to Mailpit, a
development mail server shown at http://localhost:8025 and through its API.

```bash
curl -s localhost:8025/api/v1/messages | jq -r '.messages[].Subject'
curl -s localhost:8025/api/v1/message/latest | jq -r .Text
```

A real mail server goes in `smtp_smarthost` in `monitoring/alertmanager.yml`, with
`smtp_auth_username` and `smtp_auth_password_file`. CI runs the rule tests in
`monitoring/alerts_test.yml`.

```bash
docker compose run --rm alerts
```

## Logs

The servers log joins, leaves, chat, learned skills and errors with Abseil's
[`LOG()`](https://abseil.io/docs/cpp/guides/logging), which `StartLogging`
(`server/telemetry/logging.h`) sends to their output, with an entry per line.

```
I1224 11:04:05.123456    1234 server.cc:592] bob left
```

A line starts with its level, the month and day, the time, the thread and the place in the code.

| Level | Stream | `level` in Loki | Covers |
|---|---|---|---|
| `INFO` | `stdout` | `info` | The game's events, and requests refused for a player's mistake, such as a wrong password |
| `WARNING` | `stdout` | `warning` | Trouble a server recovers from, such as ticks let go, a client that stopped reading or a player whose lease went to another instance |
| `ERROR` | `stderr` | `error` | Work that failed, such as a save, or a call to MySQL, Redis or Consul |

[Loki](https://github.com/grafana/loki) keeps the logs of all game containers past the container's
life, and Grafana queries them beside the metrics.

- Loki runs as one process (`monitoring/loki.yaml`) on the volume `loki`, keeping a week. It indexes
  labels, not text, which keeps storage cheap.
- [Alloy](https://github.com/grafana/alloy) finds the containers of the Compose project, `nanommo`
  unless `COMPOSE_PROJECT_NAME` names another, through the read-only Docker socket at a 5 s interval
  and streams their output to Loki
  (`monitoring/config.alloy`), labelled `service` (`server`, `saver`, ...) and `stream` (`stdout`,
  `stderr`). Lines of our servers get the `level` of the table above, from their stream and, for
  warnings, the `W` they start with. Other images such as MySQL write all to `stderr` and have no
  `level`.
- Docker keeps the last 30 MB of the log of each of our servers, in three files (`x-logs` in
  `compose.yaml`).
- Explore, http://localhost:3000/explore, searches Loki with LogQL.

```
{service="server"}                       # the world server's lines
{service="server"} |= "joined"           # the ones that say joined
{service=~"server|login|saver", level="error"}     # what went wrong
{service="server", level="warning"}                # what the world server recovered from
```

The server dashboard ends with errors a minute by service (`count_over_time` over `stderr`) and the
live lines, newest first, which puts a spike and its minute's lines on one page.

Loki evaluates `monitoring/loki-rules.yml` at a 15 s interval and sends to the same Alertmanager
([Alerts](#alerts)).

| Alert | Fires when |
|---|---|
| `SaverFailing` | The saver has written errors for a minute, for example while MySQL is down |

A failing saver carries on with unsaved players kept in Redis, invisible to the game and the metrics,
which is why this alert reads logs. Loki runs with `auth_enabled` off, and its rules sit under the
tenant it assumes, `fake`.

CI validates both configs, since Loki and Alloy refuse unknown fields.

```bash
docker compose run --rm loki-config      # loki -verify-config
docker compose run --rm alloy-config     # alloy validate
```

The checks skip the rules' LogQL. A rule Loki can't parse logs `unable to list rules` and blocks the
rest of its group, visible with `docker compose logs loki | grep rules`.

In production, Loki listens on the server's localhost, like Prometheus, and Alloy exposes no port.

## Tracing

A trace follows one request through the login server, Redis, MySQL, a world and the saver as spans,
each with a start, a duration and a parent, and shows where a slow request spent its time
([decision 38](decisions/0038-trace-requests-with-a-tracer-of-our-own.md)).

- The login server, the worlds and the saver post OTLP JSON over HTTP to `NANOMMO_OTLP_ENDPOINT`.
  Compose sets http://alloy:4318 and publishes it as http://localhost:4318 for local servers. Unset,
  a server does not trace, and tests need no collector.
- Alloy samples ([Sampling](#sampling)) and forwards to [Tempo](https://github.com/grafana/tempo),
  one process (`monitoring/tempo.yaml`) on volume `tempo`, API at http://localhost:3200.
- Tempo writes span metrics into Prometheus (`traces_service_graph_*`, `traces_spanmetrics_*`) with
  exemplars linking samples to traces.
- The traces dashboard, http://localhost:3000/d/nanommo-traces, shows the service graph, requests a
  second, the slowest durations by kind, and traces over 100 ms, which open in Explore. Anonymous
  visitors can edit, which Explore requires.

The tracer is our own, `server/telemetry/tracing.h`, with W3C `traceparent` (`00-<trace id>-<span id>-01`)
and OTLP JSON.

- A thread's open span parents spans started on it.
- Ended spans queue for a tracer thread that sends once a second or at 512, which keeps the tick
  thread off the collector.
- At 4096 queued, ended spans are dropped, as are batches the collector rejects, both counted in
  `nanommo_spans_dropped_total` by the worlds, the saver and the login server.
- A stopping server flushes for up to 2 s.

### What's traced

Spans are named for their work. The service is `login`, the world instance (such as `Ember-7777`,
since two instances can run at once) or `saver`.

| Trace | Its spans |
|---|---|
| A request to the login server | `log in`, `create account`, `enter world`, `create character`, `delete character`, `list characters` or `list worlds`, with `argon2id hash` or `argon2id verify` under a login, which is slow on purpose |
| Entering a world | The login server's `enter world`, its `issue token`, and the world's `hello` under that, with `lease player` and `load player` |
| A trade | The world's `trade`, `save players` and `publish trade`, then the saver's `save trades`, with its transaction in MySQL |
| A handover | The leaving instance's `hand over`, `pass leases` and an `issue token` for each player, and each player's `hello` on the next instance |

- Redis calls, MySQL statements and Consul requests are child spans, such as `redis GETDEL`,
  `mysql SELECT players` or `consul GET /v1/health/service/nanommo-world`, with `db.system` and
  `db.operation`. SQL is recorded with `?` for values, keys and values left out.
- A player's mistake, such as a wrong password, sets `nanommo.refused`. Server failures, such as
  MySQL down, mark the span as an error.
- Log lines written while answering a traced request end with `trace_id=`.

These aren't traced.

- The tick, which nobody waits on. At 20 a second per world it would be 1.7 million spans a day for
  what Tracy and `nanommo_tick_duration_seconds` show ([Benchmarking and
  profiling](benchmarking.md)). Its Redis and MySQL calls, and saver flushes without trades, have no
  parent and go untraced.
- Gates, crossed inside the tick between land copies in one process.
- The client, whose clocks drift by minutes and whose spans would need a public collector.
- The gateway, which passes the browser client's bytes through unchanged.

### How a trace goes from one process to another

The traceparent rides on what carries the request.

- **The token.** Issuing a world-entry token is a producer span whose traceparent follows the player
  id in the record, `token:<token>` holding `7 00-…-01`. The world redeems it at hello and puts the
  hello under it, which makes entering a world one trace. Handover tokens work the same, which makes
  a deploy one trace across both instances. The hello span starts on arrival, before Redis returns
  its trace.
- **The trades stream.** A trade record on `trades` has a `traceparent` field from `publish trade`.
  The saver's consumer span for a batch is a child of the oldest trade's span and links to the rest.
  The gap between a trade's world and saver halves is its wait in the stream, up to 5 s.

A record without a traceparent reads as before, and an unreadable one drops the trace and keeps the
player. A login session, lasting half an hour across requests, carries no trace. Logging in and
entering a world are separate traces.

### Sampling

Alloy samples at the tail (`monitoring/config.alloy`), deciding on the whole trace held in memory,
which keeps slow and failed traces that head sampling would keep at the base rate.

| Setting | Value |
|---|---|
| Wait from a trace's first span | 10 s, since a trade's saver half comes up to 5 s after its world half |
| Kept | All traces with an error, all over 100 ms, and 10% of the rest by trace id |

A late span, such as a hello whose token was issued 30 s before, follows its trace's decision.
Tempo's metrics count a tenth of the quick traces, and a log line's `trace_id` opens a trace if Alloy
kept it.

### Reading traces

Explore, http://localhost:3000/explore, searches Tempo with TraceQL, shows a trace as a waterfall and
links to its Loki lines a minute either side. Loki `trace_id` values and Prometheus exemplar dots open
traces too.

```
{ name = "hello" && duration > 10ms }               # the slow hellos
{ resource.service.name = "saver" }                 # the trades the saver took
{ traceDuration > 100ms }                           # what the dashboard lists
{ status = error }                                  # what failed
```

```bash
curl -sG localhost:3200/api/search --data-urlencode 'q={ name = "hand over" }'
curl -s localhost:3200/api/traces/<trace id>
```

### What the traces showed

In episode 87, with 100 bots, a hello took about 1 ms on the tick thread, mostly MySQL (three
statements to load the player, one for the guild, 0.15 to 0.25 ms each against 0.06 ms for Redis).
`Database::Run` prepared, ran and closed each statement, two round trips. Since 0.87.0 a connection
keeps its prepared reads and reruns one in a round trip.

| 2 ms delay on MySQL | Before 0.87.0 | From 0.87.0 |
|---|---|---|
| A statement | 4.7 ms | 2.4 ms |
| A hello | 19 ms | 9.9 ms |
| A handover's 100 hellos, blocking the next instance's tick | 1.95 s | 0.97 s |

Since 0.118.64 a dedicated thread loads the players ([Decision
71](decisions/0071-mysql-and-the-logins-on-a-thread-beside-the-tick.md)). A test with MySQL behind a proxy
that held its replies back measured the longest gap on the world's thread, on a Mac.

| MySQL's replies | Logins at once | Before 0.118.64 | From 0.118.64 |
|---|---|---|---|
| 100 ms late | 1 | 414 to 417 ms | 6 to 9 ms |
| 2 ms late | 100 | 39 to 43 ms | 13 to 32 ms |
| Not delayed | 100 | 11 to 12 ms | 11 to 12 ms |

netem, from the Dockerfile's `netem` stage, delays MySQL's replies.

```bash
docker build --target netem -t nanommo-netem .
docker run --rm --network container:nanommo-mysql-1 --cap-add NET_ADMIN --entrypoint tc \
  nanommo-netem qdisc replace dev eth0 root netem delay 2ms
docker run --rm --network container:nanommo-mysql-1 --cap-add NET_ADMIN --entrypoint tc \
  nanommo-netem qdisc del dev eth0 root                 # and back
```

In production, Tempo listens on the server's localhost, and the servers reach Alloy on the Compose
network.

## Analytics

Player actions (kills, drops, quests taken and finished, levels, potions, deaths) are events, rows in
[ClickHouse](https://github.com/ClickHouse/ClickHouse), a column store that makes counts over
millions of rows by a few columns fast.

- A world records events as it steps, with player, land, position and content ids (`Event`,
  `server/world/units.h`). Once a tick the server appends the kept kinds as JSON lines with time, world and
  subject name to the Redis stream `events` in one round trip (`server/telemetry/events.h`). The stream is
  capped near the newest million, and the tick does not wait on ClickHouse. The stream is an
  [Event Queue](https://gameprogrammingpatterns.com/event-queue.html), as Game Programming Patterns
  describes one, between two programs.
- The recorder (`nanommo_recorder`), consumer group `recorder`, reads up to 10,000 at a time, inserts
  them into the `events` table as JSONEachRow over HTTP, then acknowledges them. Unacknowledged
  events are read first after a failure or restart, which keeps them through a ClickHouse outage.
- ClickHouse creates the table from `monitoring/clickhouse/events.sql` on first start with an empty
  `clickhouse` volume, sorted by kind and time, partitioned by month and kept a year. Later changes
  need their own `ALTER TABLE`.
- `monitoring/clickhouse.yaml` turns off the tables that ClickHouse keeps about its own work, such as
  `metric_log` and `trace_log`, which grew by 560 MB a day beside 105 KB of events. `query_log` stays.
- Grafana reads ClickHouse through its plugin. The game dashboard, http://localhost:3000/d/nanommo-game,
  shows active players, kills a minute by monster, quests taken against done, items gained against
  used, deaths on the Meadows map and levels reached.

```bash
docker compose up -d --build recorder grafana
docker compose exec clickhouse clickhouse-client --user nanommo --password nanommo --database nanommo
```

```sql
SELECT kind, count() FROM events GROUP BY kind;
SELECT what, countIf(kind = 'take') AS taken, countIf(kind = 'turn_in') AS done
FROM events WHERE kind IN ('take', 'turn_in') GROUP BY what;
```

In production, ClickHouse listens on the server's localhost.
