# Monitoring, logs, traces and analytics

## Monitoring and load

The servers expose Prometheus metrics, from which the objectives in [Reliability](reliability.md)
are made.

| Process | Port | Prometheus finds it by |
|---|---|---|
| World | 9464, http://localhost:9464/metrics | Consul, the name as the `world` label, plus `campus="1"` on a Campus Martius ([Worlds](worlds.md#campus-martius)) |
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
| `nanommo_world_bytes` | | Each client's world a tick, the datagrams with the client's part (histogram) |
| `nanommo_world_pieces_total` | `how` | Players and monsters in the clients' worlds, sent `whole`, sent as a place alone when they `moved`, `still` as the client has them, or `held` back by the budget |
| `nanommo_save_duration_seconds` | | Saving players, a tick |
| `nanommo_storage_duration_seconds` | | From asking the storage thread for a login or a MySQL change to the answer, with the wait in the queue |
| `nanommo_bytes_sent_total`, `nanommo_messages_received_total` | | Bytes sent, messages received |
| `nanommo_chat_lines_total` | `result` | Chat lines, said, whispered, nearby, rolled or refused |
| `nanommo_chat_relay_duration_seconds` | | Chat from the other instances of the world, from Redis taking it to this server having it (histogram, whose count is the entries that came) |
| `nanommo_stories_total`, `nanommo_story_duration_seconds` | `result` | Stories asked for, told, refused or failed, and their time |
| `nanommo_players_dropped_total` | `why` | Players dropped unsaved |
| `nanommo_war_kills_total` | | War kills handed to the saver, which the MySQL war scores should add up to |
| `nanommo_battle_kills_total`, `nanommo_captures_total`, `nanommo_towers_taken_total` | `faction` | Campus Martius kills, standards and towers taken, from zero at the start |
| `nanommo_field_duration_seconds` | | Campus Martius bosses and towers, a tick |
| `nanommo_bot_world_age_seconds` | `transport` | Bots. Age of the world on a player's screen |
| `nanommo_bot_login_duration_seconds` | `result` | Bots. Logins, timeouts included |
| `nanommo_duplicate_items` | | Saver. Serials that more than one item in MySQL has after the last flush, zero unless an item was copied ([Copied items](anti-cheat.md#copied-items)) |
| `nanommo_saver_flushed_timestamp_seconds`, `nanommo_unsaved_players` | | Saver. End of the last good flush, players waiting for the next |
| `nanommo_login_duration_seconds` | `result` | Login server. Time to answer, `ok`, `refused` or `failed` |
| `nanommo_login_limited_total` | `per` | Login server. Logins and new accounts turned away for too many tries, per `address` or per `account` ([Accounts](accounts.md)) |
| `nanommo_clients_stalled_total` | | Clients let go once over a megabyte waited to be sent to them ([Networking](networking.md#a-client-that-stops-reading)) |

`compose.yaml` starts the servers, MySQL and Redis with Prometheus, scraping the worlds at a 2 s
interval, and Grafana, provisioned from `monitoring/`. The server dashboard sums a world's instances
and the Campus Martius of that world, and plots tick p50 and p99 beside the mean time of the monsters, the worlds
and the delta, client worlds a tick, pieces a second by `how`, and the Campus Martius counts by
faction with the field time.

```bash
docker compose up -d --build
```

Prometheus scrapes MySQL as well, through the MySQL server exporter (`mysqld-exporter`, job
`nanommo-mysql`), and the nanoMMO MySQL dashboard plots the connections, buffer pool hit rate,
queries a second by command and slow queries a minute. Redis goes through the Redis exporter
(`redis-exporter`, job `nanommo-redis`) onto the nanoMMO Redis dashboard ([The queues in
Redis](#the-queues-in-redis)). Prometheus also probes the website's health check,
`http://web:8080/up`, through the blackbox exporter (`blackbox-exporter`, job `nanommo-uptime`), and
the nanoMMO website dashboard shows whether it is up and the check's time by phase.

### What the panels compute

The servers expose gauges, which go up and down, counters, which grow by one per event and start at 0 with their process,
and histograms, which count their values into buckets (`server/telemetry/metrics.cc`). The panels and the alerts derive
the rest from them.

A window $w$ of a counter has the samples $c_1, \dots, c_n$ from the times $t_1, \dots, t_n$, which are 7 or 8 in 15 s. `rate` adds up how much the counter grew from sample to sample. A sample below the one before it comes from a new
process, and counts in full.

$$
\text{rate}_w(c) = \frac{1}{t_n - t_1} \sum_{i=2}^{n} \begin{cases} c_i - c_{i-1} & c_i \ge c_{i-1} \\ c_i & c_i < c_{i-1} \end{cases}
$$

What a process counted after the last scrape, which is up to 2 s, is missing from the sum.

A histogram has the sum and the number of the values as counters too. The mean time of the monsters, the worlds
and the delta is the rate of one over the rate of the other.

$$
\bar{x} = \frac{\text{rate}_w(\text{sum})}{\text{rate}_w(\text{count})}
$$

For a percentile, bucket $j$ counts the values up to the bound $u_j$, including those in the buckets below it, and $u_0 = 0$. With $N_j$ for the rate of that bucket, summed over the instances of a world, and $N$ for the rate of all values,
`histogram_quantile` looks for the first bucket with $N_j \ge q N$, and places the quantile $q$ in it as if the values were
spread evenly.

$$
x_q = u_{j-1} + (u_j - u_{j-1}) \frac{q N - N_{j-1}}{N_j - N_{j-1}}
$$

Out of 300 ticks with 290 up to 10 ms and 298 up to 20 ms, the p99 is $10 + 10 \cdot \frac{297 - 290}{298 - 290} = 18.75$ ms.

- The error is smaller than the bucket, which is 10 ms wide for a tick between 10 and 50 ms.
- A percentile above the last bound is drawn at that bound. A tick of 12 s shows as 1 s.
- The rates of the buckets are summed before the percentile is taken, since the p99 of two instances doesn't follow from
  the p99 of each.

### The queues in Redis

What the servers pass on to each other waits in Redis, in streams and in sets of keys. The nanoMMO Redis
dashboard, http://localhost:3000/d/nanommo-redis, shows how much of it waits and how fast it comes in, beside
the commands a second and the memory.

![The nanoMMO Redis dashboard with the events of the recorder, the queues of the saver and the chat between two instances](screens/grafana-redis.webp)

| Key | Written by | Read by | A sign of trouble |
|---|---|---|---|
| `events`, a stream | The worlds | The recorder, into ClickHouse | `redis_stream_group_lag` grows, since the recorder doesn't keep up or is down. The stream is cut at about a million entries |
| `trades`, `war_kills`, streams | The worlds | The saver, into MySQL, which then removes them | `redis_stream_length` stays above zero for longer than a flush, five seconds |
| `players:unsaved`, `items:unsaved`, `players:saving`, sets | The worlds | The saver | `redis_key_size` grows from flush to flush |
| `chat:<world>:live`, a stream | The instances of a world | The other instances ([Between instances](chat.md#between-instances)) | `nanommo_chat_relay_duration_seconds` is far above a few milliseconds |

With $\lambda$ entries a second coming in and $\mu$ that the reader takes, the length $L$ of a queue grows or shrinks by
their difference. While it is steady, [Little's law](https://en.wikipedia.org/wiki/Little%27s_law) gives the time $W$ that
an entry waits.

$$
L(t) = L(0) + (\lambda - \mu)\, t \qquad W = \frac{L}{\lambda}
$$

The panel of the entries added shows $\lambda$, and that of the events the recorder hasn't read shows $L$. A recorder that
was down for $T$ seconds finds $\lambda T$ events waiting, and has caught up after $\lambda T / (\mu - \lambda)$ seconds. Once
$\lambda T$ passes a million, the stream has dropped the oldest.

The exporter reads the keys that `compose.yaml` names for it, which spares Redis a scan of all keys at a
scrape interval of 2 s. A world with another name needs the chat stream of that world added there.

| Service | URL |
|---|---|
| Grafana, on the nanoMMO server dashboard | http://localhost:3000 |
| Prometheus | http://localhost:9090 |
| Pyroscope ([Benchmarking and profiling](benchmarking.md)) | http://localhost:4040 |

`nanommo_bot` plays like a player, which makes the servers count, save and send as they would for
players.

Bots log in as bot1, bot2 and up, creating the account the first time. A bot that loses the world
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
and invite the rest. A leader without the founding fee hunts and gathers aurei near the camp until it
can pay the price in `data/guilds.txtpb`. The keeper of a town uses the game-master command `/aurei` for
the shortfall when it founds a guild. A bot at war waits at the camp, in lines of five 8 m west (Red)
or east (Blue) of the spawn, until that side is all in or 90 s after joining, then targets the nearest
enemy in sight before monsters and quests (`tools/bot/war.h`).

With `campus`, sworn bots ask their herald to go while Campus Martius has over a minute left, and
follow the `Move` there and back as for a handover (`tools/bot/campus.h`). There they pick targets
in this order.

- One bot in two by number fights a rival within 6 m first.
- The rest go for one of the three closest standards that others hold, chosen by bot number to spread
  the faction, and attack the boss there.
- Once their faction holds two standards, all the bots storm the base with the fewest towers left, since
  a tower outlasts bots that come in ones and twos.
- On the way they fight rivals within 25 m.

In a fight, a bot decides once or twice a second (`Bot::Engage` in `tools/bot/bot.cc`, `tools/bot/bout.h`).

| Share of the decisions | What it does |
|---|---|
| One in five, within 3 m of the edge of the target | Runs a step around the target for 0.4 s, half of the bots one way and half the other |
| One in four of the rest | Uses a skill that is ready. One that heals waits until the bot has less than 60% of full health, and one that hits all around until the target is in reach |
| The others | Goes on with the swing |

On the run, a bot dashes over open and dry ground, at varied times (`Dashing`, `tools/bot/dashing.h`).

| When | Dashes |
|---|---|
| Over 6.5 m left to run, after half a second in one direction | 7 to 20 s apart |
| The same in a battle, a war or after a target | 3.5 to 9 s apart |
| In the area of a monster's skill or on corrupted ground | Out of it, three times in five |

With `town`, one bot logs in per name in the file, 2 s apart, whatever the third and fourth
arguments say, as that name under an account of `v` and a hash of the name, with a build, skin and
hair from the same hash. The bots stroll round the first land's town, and names added to the file
come in after the rest. They take the lines added to `commands.txt` beside the file after the swarm
starts, each `<name> <command> [<word>]`, which the watcher of a stream's chat writes
(`tools/bot/main.cc`).

- Bots follow the player that `NANOMMO_TOWN_FOLLOW` names from their login, in a loose crowd of
  groups of two to four, a few who stand alone and a few who sit at the edge (`CrowdSpotOf`,
  `tools/bot/crowd.h`). The layout comes from a hash of the bot number, which gives the members of a
  group the same center without a message between them. Members stand about 1.2 m apart, groups at
  least 1.9 m, and the crowd reaches 3.6 m plus 1.55 m times the square root of the number in it. A group
  whose places are blocked by a wall, a tree or water moves closer or round the player, and a bot
  steps aside where somebody already stands within 0.8 m.
- A group stands at least 1.6 m from the campfires of the town, which burn within 0.8 m (`CanStand`).
- A bot that stands faces the center of the group, one of the members, the player or, if it is
  alone, somebody near or the view, and picks anew after 7 to 21 s. Since the server faces a player
  where it moves, a turn is a row of steps of a centimeter (`Turning`). Groups shift by up to half a
  meter after 45 to 95 s, and the crowd shows one emote in about 20 s, whatever the size.
- When the player pets a pet with `/pet`, the followers who have one pet theirs too, each after 0.3 to 2 s
  (`Gestures`), sitting ones included. They also do it now and then among their other emotes. A `pet` line
  asks one bot for it, or all of them in the name of the keeper, as in `Skykeeper pet`.

  ![The player kneels by a brook under a row of hearts, while the chat tells who else pets their pet](screens/town-pets.webp)

- When the player sits down on a bench, a chair or a throne, the followers take the free seats within 16 m on the same
  floor (`SeatSearch`, `tools/bot/seat_search.h`). A bot takes the bot number as the place to begin in the list by distance, which spreads
  them without a message, and goes on to the next seat when somebody else is on it or after 15 s on the way. Those left
  without one stay in the crowd. They get up when the player walks off.
- The crowd stays while the player moves within 4.5 m. Past that, bots set off after 0.1 to 2.5 s,
  each at a pace between 82% and 100% of the full speed, on a line that bends and sways, and
  walk until they fall 3 to 7 m behind. They take their places again once the player has stood for
  0.3 to 1.8 s. More than 14 m from the place it takes, or blocked on the way, a bot asks the world to walk it
  there, which goes round trees, rocks and walls.
- `NANOMMO_TOWN_FOLLOW_SHARE` is the share of the bots that follow at a time, 0.6 by default. Groups
  take turns, about five and a half minutes with the player and three and a half elsewhere, which
  keeps between 48% and 68% of 25 bots with the player (`Follows`). The others hunt by the lake or in
  the old wood, watch the clockwork figures or the fountain, go from shop to shop or walk the
  streets, at places read from the land (`tools/bot/outing.h`). They then run back to where they last
  saw the player, and count as lost after 50 s and another second per 6 m of the way. A share of 1
  keeps all with the player at all times. Bots whose names come in later, and those told to `follow`,
  stay for four minutes first.
- In [joined lands](worlds.md#joined-lands) a group spends a turn elsewhere in the land where it
  starts or in one next to it, which are equally likely (`LandOfTurn`). From the Meadows, two groups in
  three set out for Candlemere or the Ashlands on foot, which takes about a minute, and walk back over
  the border when their turn ends. A bot that finds no way there spends the turn where it is.
- `NANOMMO_TOWN_FLYERS` is the number of followers that fly with the player, 6 by default and 8 at
  most, while 0 keeps them on the ground (`tools/bot/escort.h`). The places go to the nearest
  followers who have a mount with wings (`FillWing`). They get on once the player sits on such a mount
  outside the town, take off up to 1.5 s after the player, and get off again when the player does.
  The other followers wait below.
- A flyer holds a place 6 to 20 m from the player, beside or ahead, up to 2.6 m higher or lower, and
  sways about it (`StationOf`). The places are at least 6 m to the side of the line from the player
  to the camera. While the player hovers or stands on an island, the flyers circle at 13 to 24 m and
  4.5 m/s, and after 150 s round an island they land.
- Once the player lands, the flyers glide to dry, open ground near them and sink onto it
  (`LandingNear`). A flyer also lands when it has lost the place it had or the player, who counts as lost
  after 2 s out of sight or past 55 m. One that has been blocked for 1.5 s backs off to the side and
  up, and lands after the fourth time within 12 s of each other. If it finds no way down, it counts
  as lost, and the keeper summons it to the player, which ends the flight.
- With `NANOMMO_TOWN_KEEPER` set, the keeper hands out the mounts (`Swarm::Saddle`), one character at
  a time, to as many as `NANOMMO_TOWN_FLYERS` divided by the share that follows, which is 10 by
  default. It gives the character the first item of `items.txtpb` whose mount has wings, summons the
  character and drops the item, which the character picks up once the world has saved the bag of the
  keeper, and equips. A character with a full bag throws down the item in the last slot first and
  picks it up again afterwards. The characters keep their mounts in the database.
- In a war between two guilds of the town, their members meet on a field at (-85, -70) of the
  Meadows, west of the town (`tools/bot/war.h`). They gather at two camps 30 m apart, where a bot
  moves to another place in the lines after 3 s, and charge at the same moment, for 31 of each 40
  seconds by the clock. Enemies outside the field let each other pass, since both guilds return to life
  in the square.
- A bot takes a trade from anyone who asks within reach, and gives the stack in the bag that is worth the
  most without being worth more than what it gets, by the prices of the merchants (`Barter`,
  `tools/bot/barter.h`). In a full bag it makes room for what it's offered, by destroying one stack at a
  time of the item that it has the most stacks of (`InTheWayOfTrade`). It stands still meanwhile and cancels
  after 60 s without a change. An invitation to a party is accepted too, and a bot that follows nobody goes
  with who invited it for 10 minutes. A duel is accepted at the next step of the stroll.
- The bots of the town join a faction battle through their herald from three minutes before the fight
  (`Calls` in `tools/bot/campus.h`), and fight there like the bots of `campus`.
- While the player fights a monster, the followers fight too, as in the table above, and the server runs them
  up to their target. The first twelve who follow take the monster
  that the player swings at or hits, or after a blow on them the nearest within 6 m of them, and the
  others take the ones within 10 m, or watch. They follow again once it's dead, 20 m from the player,
  or 8 s have passed without a swing, a hit or a blow. `stroll` sends a bot back round the town until
  the next login.
- A bot picks up what it earned as it goes, without a stop. With the keys it walks by, it asks for all
  drops in reach once a second while one of them belongs to it, and out of a fight it walks to one of
  the drops it earned within 12 m, once per drop (`tools/bot/gather.h`). It leaves other players' drops.
- `hunt` takes a bot out to quests and fights near the town for two minutes, and `duel` has it
  challenge another viewer's character, picked at random, for a minute. `say` speaks a line from a
  short list, such as `hi` or `gg`, while `skill` uses a skill at random, at the monster
  it fights if it fights one, since a skill at one foe with none picked is dropped.
- The game master that `NANOMMO_TOWN_KEEPER` names, whom the servers' `NANOMMO_GAME_MASTERS` has to
  list, logs in first and vanishes. It changes the `weather`, the `time` of day and the `wind` when
  a viewer asks, printing the weather once it changes. The sky belongs to a land, and with
  `NANOMMO_TOWN_FOLLOW` set the keeper joins the followed player with `/summon` before each change.
  A line in the name of the keeper, such as `Skykeeper battle 5,15`, opens Campus Martius with 5 minutes of
  lobbies and 15 of fighting, like `/battle 5 15` from a game master.
- `NANOMMO_TOWN_CROWD` names a second file of names, which join after those of the town.
- The bots read both files again every 10 s. A character whose name is gone from them for two reads in a
  row logs out, and logs in again within 10 s of the name coming back (`Attendance`, `tools/bot/attendance.h`), so
  a script that rewrites the crowd's file fills and empties the world. New names log in one after
  another, spread like those at the start.
- `NANOMMO_TOWN_FOLLOWERS` is the most bots that follow at a time. With 200 characters in and a limit of
  40, one in five follows, and the others go about the land. 0, the default, sets no limit.
- With `NANOMMO_TOWN_FOLLOW` set, the keeper swears the characters to the faction of the followed
  player with `/side` as they come in. It summons a follower to their side with `/summon` once the
  follower has lost sight of them for 5 s while alive and out of a hunt, a duel or a turn elsewhere,
  at most once in 20 s per character, which fetches it from another land as well (`Swarm::Gather`).
  Nine go along into a dungeon (`kMostDelvers`, `tools/bot/follow.h`), the viewers' characters first. The
  others wait until a bot sees the player outside, or go back to the town.
  Once the player has been out of everybody's sight for a minute, as after a logout, the keeper
  summons those in other lands back to the town, and one character looks for the player every 20 s.
- With `NANOMMO_TOWN_GUILD` set, the keeper founds a guild of that name and leads it, then asks the
  characters in as they come, one a second, as the server lets a player act on guilds once a second,
  and again a minute later while one hasn't joined. The characters say yes to that guild alone, and
  a character already in a guild from outside the town stays there (`Swarm::Enrol`).
- `NANOMMO_TOWN_GUILD` takes several guilds with commas between them, such as
  `PleaseSubscribe I,PleaseSubscribe II`. A character belongs to one of them by a hash of the name, and
  leaves another of the town's for it. The first of the members to come founds a guild after the
  first. The keeper swears two thirds of a guild's members to one faction, the first guild to that of the
  followed player and the second to the next one (`RivalFaction`). The last third of both guilds goes to
  the third faction, which makes the three sides of Campus Martius equal (`TurnsFor`). Those who swear to
  another faction than the followed player leave that player's party as well.
- The leader of a town's guild says yes to a guild that asks it to war. While the war lasts, a
  character goes for the nearest enemy within 18 m and follows again once none is left there
  (`Bot::Stroll`).

```bash
./build/bin/nanommo_bot localhost localhost 100 10
./build/bin/nanommo_bot localhost localhost 100 10 101 tcp
./build/bin/nanommo_bot localhost localhost 100 30 1 udp war
./build/bin/nanommo_bot localhost localhost 60 10 1 udp campus
```

About sixty times a second a bot reads the age of the newest world it has from the time the server stamps on it,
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
| `WorldFallingBehind` | A world runs under 19 of the 20 ticks a second for a minute |
| `WorldDown` | A world that was a target in the last day has been down for a minute |
| `TicksBurningBudget`, `TicksDrainingBudget`, `LoginsBurningBudget`, `SavesBurningBudget` | An error budget burns fast (page) or steadily (ticket), in the `slos` group ([Reliability](reliability.md#alerts-on-how-fast-a-budget-burns)) |
| `ItemsDuplicated` | `nanommo_duplicate_items` is above zero for a minute |
| `LoginsLimited` | More than 10 logins are turned away in five minutes, per address or per account, for a minute |
| `WebsiteDown` | The website's health check fails, or the probe can't be scraped, for a minute |

- `WorldFallingBehind` sums a world's instances, two of which tick during a handover, and splits
  off the Campus Martius by `campus`, because Ember plus the 20 of the Campus Martius would hide Ember
  falling behind.
- A stopped world leaves Consul and the scrapes, which `up == 0` misses. A stuck tick stops the
  heartbeat, Consul drops the world, and `WorldDown` fires. A Campus Martius alerts and spends the
  tick budget apart from the world it belongs to.
- `ItemsDuplicated` means a serial on two items, a dupe ([Copied items](anti-cheat.md#copied-items)).

Alertmanager, http://localhost:9093, emails alerts as they fire and resolve, to Mailpit, a
development mail server shown at http://localhost:8025 and through an API.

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

A line starts with the level, the month and day, the time, the thread and the place in the code.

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
live lines, newest first, which puts a spike and the lines of that minute on one page.

Loki evaluates `monitoring/loki-rules.yml` at a 15 s interval and sends to the same Alertmanager
([Alerts](#alerts)).

| Alert | Fires when |
|---|---|
| `SaverFailing` | The saver has written errors for a minute, for example while MySQL is down |

A failing saver carries on with unsaved players kept in Redis, invisible to the game and the metrics,
which is why this alert reads logs. Loki runs with `auth_enabled` off, and the rules sit under the
tenant it assumes, `fake`.

CI validates both configs, since Loki and Alloy refuse unknown fields.

```bash
docker compose run --rm loki-config      # loki -verify-config
docker compose run --rm alloy-config     # alloy validate
```

The checks skip the rules' LogQL. A rule Loki can't parse logs `unable to list rules` and blocks the
rest of the group, visible with `docker compose logs loki | grep rules`.

In production, Loki listens on the server's localhost, like Prometheus, and Alloy exposes no port.

## Tracing

A trace follows one request through the login server, Redis, MySQL, a world and the saver as spans,
each with a start, a duration and a parent, and shows where a slow request spent the time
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

The tracer is ours, `server/telemetry/tracing.h`, with W3C `traceparent` (`00-<trace id>-<span id>-01`)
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

| Trace | The spans |
|---|---|
| A request to the login server | `log in`, `create account`, `enter world`, `create character`, `delete character`, `list characters` or `list worlds`, with `argon2id hash` or `argon2id verify` under a login, which is slow on purpose |
| Entering a world | The login server's `enter world` and `issue token`, and the world's `hello` under that, with `lease player` and `load player` |
| A trade | The world's `trade`, `save players` and `publish trade`, then the saver's `save trades`, with the transaction in MySQL |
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
  profiling](benchmarking.md)). The Redis and MySQL calls of a tick, and saver flushes without trades, have no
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
  the trace.
- **The trades stream.** A trade record on `trades` has a `traceparent` field from `publish trade`.
  The saver's consumer span for a batch is a child of the oldest trade's span and links to the rest.
  The gap between a trade's world and saver halves is the wait in the stream, up to 5 s.

A record without a traceparent reads as before, and an unreadable one drops the trace and keeps the
player. A login session, lasting half an hour across requests, carries no trace. Logging in and
entering a world are separate traces.

### Sampling

Alloy samples at the tail (`monitoring/config.alloy`), deciding on the whole trace held in memory,
which keeps slow and failed traces that head sampling would keep at the base rate.

| Setting | Value |
|---|---|
| Wait from a trace's first span | 10 s, since a trade's saver half comes up to 5 s after the world half |
| Kept | All traces with an error, all over 100 ms, and 10% of the rest by trace id |

A late span, such as a hello whose token was issued 30 s before, follows the decision about the trace. A log line's `trace_id`
opens a trace if Alloy kept it.

Tempo makes the metrics from the traces that were kept, which have more slow ones among them than all traces do. With $s$
for the share of traces that failed or took over 100 ms, $K$ is the share kept, and $s'$ that of the slow ones in it.

$$
K = s + 0.1\,(1 - s) \qquad s' = \frac{s}{K}
$$

With one slow request in a hundred, $K$ is 10.9% and $s'$ 9.2%. This changes what two panels of the traces dashboard show.

- The requests a second are those of the kept traces, $K$ times the real number.
- The 99th percentile is that of the kept traces. Where it is above 100 ms, a share of $0.01 K$ of all requests takes longer,
  which makes it the 99.89th percentile of all requests in this example. The percentiles of all logins come from
  `nanommo_login_duration_seconds`, on the reliability dashboard.

### Reading traces

Explore, http://localhost:3000/explore, searches Tempo with TraceQL, shows a trace as a waterfall and
links to the Loki lines of that trace a minute either side. Loki `trace_id` values and Prometheus exemplar dots open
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

With 100 bots, a hello took about 1 ms on the tick thread, mostly in MySQL (three statements to load the
player, one for the guild, 0.15 to 0.25 ms each against 0.06 ms for Redis). Two changes came out of that.

A connection keeps the prepared reads and runs one again in a single round trip. Preparing, running and
closing each statement takes two.

| 2 ms delay on MySQL | Prepared each time | Kept |
|---|---|---|
| A statement | 4.7 ms | 2.4 ms |
| A hello | 19 ms | 9.9 ms |
| A handover's 100 hellos, blocking the next instance's tick | 1.95 s | 0.97 s |

A dedicated thread loads the players ([Decision
71](decisions/0071-mysql-and-the-logins-on-a-thread-beside-the-tick.md)). A test with MySQL behind a proxy
that held the replies back measured the longest gap on the world's thread, on a Mac.

| MySQL's replies | Logins at once | Loaded on the world's thread | On the dedicated one |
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
  need a separate `ALTER TABLE`.
- `monitoring/clickhouse.yaml` turns off the tables that ClickHouse keeps about the work it does, such as
  `metric_log` and `trace_log`, which grew by 560 MB a day beside 105 KB of events. `query_log` stays.
- Grafana reads ClickHouse through a plugin. The game dashboard, http://localhost:3000/d/nanommo-game,
  shows active players, kills a minute by monster, quests taken against done, items gained against
  used, deaths on the Meadows map, levels reached, items crafted, fish caught and resources
  harvested.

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
