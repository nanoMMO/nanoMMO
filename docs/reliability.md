# Reliability

The game's objectives, how they are measured and alerted on, the policy when a budget runs out, and
the results of breaking the game on purpose. The reasoning is
[decision 39](decisions/0039-objectives-with-error-budgets-and-chaos-in-staging.md).

## Objectives and error budgets

An indicator (SLI) is the share of events that went well for players, an objective (SLO) the share
it must reach over 30 days, and the remainder the error budget.

| Indicator | Good, out of all | Objective | Budget, a month |
|---|---|---|---|
| Ticks on time, each world | Ticks that ran within their 50 milliseconds, out of the 20 a second a world owes | 99.9% | 51,840 ticks, as long as 43 minutes frozen |
| Logins answered | Requests the login server answered within five seconds, a refusal such as a wrong password counting as answered, out of all | 99% | 1% of them |
| Saves fresh | Time with the saver's last good flush under 30 seconds old | 99.9% | 43 minutes, 12 seconds |

43 minutes is 0.1% of 30 days (the SRE book, Appendix A, "Availability Table").

| Indicator | Source | Exposed by |
|---|---|---|
| Ticks | `nanommo_tick_duration_seconds` histogram, 20 being `kTicksPerSecond` in `server/main.cc` | Worlds |
| Logins | `nanommo_login_duration_seconds` | Login server, port 9467 |
| Saves | `nanommo_saver_flushed_timestamp_seconds` | Saver |

A world down, or gone from the targets after being there in the last day, misses all its ticks,
and a missing saver counts as stale. A world more than a second behind drops its missed ticks
(`NextTick`, `server/tick.h`). Before episode 89 it replayed them back to back, which scored a
twelve-second freeze as one missed tick.

### The rules

The `slos` group in `monitoring/alerts.yml` records the failure share of each indicator at a 30 s
interval, per world for the ticks over the last minute, and from those over 5 min, 30 min, 1 h, 6 h
and 3 d (`world:nanommo_tick_errors:ratio_rate5m` and so on), with the same windows for logins and
saves. Since `rate()` divides by its whole window, a fresh Prometheus would read its first minutes
as nearly all ticks missed, which is why a world's minute counts once it has a minute of samples and
a longer window once Prometheus has watched half of it.

### Alerts on how fast a budget burns

A burn rate of 1 spends a month's budget in the month, and 14.4 in two days. As in the SRE
Workbook, chapter 5, "Alerting on SLOs", alerts pair a long window with one a twelfth as long, which
fires on real burning and clears soon after it stops.

| Alert | Severity | Burn rate | Over | Spends of the month's budget |
|---|---|---|---|---|
| `TicksBurningBudget`, `LoginsBurningBudget`, `SavesBurningBudget` | page | 14.4 | an hour, and the last five minutes | 2% in the hour |
| the same | page | 6 | six hours, and the last 30 minutes | 5% in the six hours |
| `TicksDrainingBudget` | ticket | 1 | three days, and the last six hours | 10% in the three days |

- A freeze of a few seconds burns fast over five minutes but slowly over the hour, and pages nobody
  (checked in `alerts_test.yml`).
- The logins' alert needs ten logins in the hour, fewer being indistinguishable from bad luck.
- An alert's value is its burn rate and its severity a label. Alertmanager mails all to one address
  for now.

The reliability dashboard, http://localhost:3000/d/nanommo-reliability, shows budgets left this month,
burn rates over the hour and five minutes with lines at 6 and 14.4, ticks, logins, saves, the bots'
world age, players dropped, errors by service, firing alerts, and chaos runs as annotations.

### When a budget's spent

A spent budget makes the next episode about reliability, whatever was planned, until it recovers. A
budget with plenty left is room for risk, such as a deploy, an experiment or a new feature. With one
maintainer, that is the whole policy.

## Chaos experiments

The [Principles of Chaos Engineering](https://principlesofchaos.org/) define chaos engineering as
"the discipline of experimenting on a system in order to build confidence in the system's
capability to withstand turbulent conditions in production". `tools/bench/chaos.sh` defines a steady
state, puts one fault in at a time, in staging, while bots play, and observes
([Benchmarking](benchmarking.md#chaos-experiments) covers running it and its report).

The principles also call for experiments in production, like Netflix's Chaos Monkey killing instances
behind balancers. nanoMMO runs one instance per world on one server, where a kill is an outage, which
is why the tool refuses a deployment's stack. Staging is one machine with bots, which tests our code
against Redis and MySQL failures but not a real network.

### What the experiments found

Runs had 100 bots in Ember, ten more logging in per fault, and an empty Frost as control. Before is
0.88.0 (the measurements and the tool), after is 0.89.0 (with the fixes). Reports are JSON with trace
ids.

| Experiment | Before | After |
|---|---|---|
| Redis frozen 5 s (`redis-pause 5`) | Ember froze, its world 5.9 s old at worst. It replayed the 100 owed ticks and counted 1 missed | Timeouts alone (0.89.0 step 1): 3 ticks a second, world 0.7 s old, 88 ticks missed. With failing fast (step 2, measured with all fixes): 4 ticks missed, world 0.3 s old at worst, nobody dropped |
| Redis frozen 12 s | Ember froze and dropped all 101 players when Redis returned, their leases expired. 1 tick missed by the count. Steady 38 s later. [The postmortem](postmortems/2026-11-18-a-redis-pause-dropped-everyone-in-ember.md) | Ember ticked on, 10 missed, world 0.5 s old at worst, and still dropped all 101, their leases having expired in Redis, as leases do when Redis is gone longer than they last. Open, in the postmortem |
| Redis stopped 15 s (`redis-down 15`) | Worlds ticked on, calls failing at once. Ember dropped all 101 when Redis returned. 28 logins failed | The same, with 29 logins failed |
| A trade while Redis is down, for 1.1 s | Giver and taker both kept the sword. One serial in two bags in MySQL, twice out of twice, `ItemsDuplicated` fired | Called off. The save failed, both were dropped unsaved and returned with their own sword. No duplicate serial |
| MySQL frozen 15 s (`mysql-pause 15`) | Worlds unaffected. Joins failed as the login server, needing MySQL first, hung. It timed one login at 13.7 s and the rest as quick | Logins failed after MySQL's 3 s, then at once for 5 s. 43 failures counted, `LoginsBurningBudget` paged. The saver fell 25 s behind, under the 30 s that counts against saves. Worlds unaffected |
| MySQL 50 ms slower for a minute (`mysql-slow 60`) | Joins held Ember's thread between ticks, invisible to the tick indicator. No tick missed, world 0.23 s old at worst, from 0.06 | Much the same, 8 ticks missed, world 0.27 s at worst. Loading players off the tick thread is open |
| The saver killed mid-flush (`saver-kill 8`) | 88 bots' MySQL rows stayed behind Redis permanently, while the saver reported nobody waiting and fresh flushes | The restarted saver put the batch back and saved it. No row behind |
| The login server frozen 20 s (`login-pause 20`) | Logins waited the 20 s, counted by the login server as answered in time | Logins gave up after 5 s, the bots counted 3 timeouts and logged in once it was back. The login server's metrics still saw no problem, which is why the bots count theirs |
| Consul stopped 30 s (`consul-down 30`) | Play went on. Logins went through with an empty world list, and 54 error lines | Play the same. The login server gives the worlds it listed in the last half minute (unmeasured, the bots don't read the list) |
| Alloy frozen 60 s (`telemetry-pause 60`) | Worlds unaffected, the tracer not waiting on its collector. 221 spans dropped | The same, 230 spans dropped |

Before the fixes, an hour of these left the ticks' budget at 100% to within a tenth of a percent,
though one dropped all players in Ember, and spent the logins' budget three times over. The tick
indicator measured the wrong thing, which 0.89.0's catch-up cap fixes. Frozen telemetry had no
effect, as episode 87 intended, which counts as a result.

### A war's kills counted twice

Episode 92's `war-replay` tests a batch the saver reads twice. The 100 bots fight a guild war for a
minute, MySQL answers 200 ms late (a flush waits a couple of seconds), the bots leave, and once the
saver has taken a batch with kills, Redis hangs for ten seconds. MySQL commits the batch, the saver
can't remove the kills from the stream, and the next flush rereads them. The bots leave first, which
keeps kills out of the Redis outage. The report compares `nanommo_war_kills_total` with the MySQL
scores after the saver catches up.

| Run | Before, at 0.92.0's step 2, with kills added to counts | After, at step 3, with a row for each kill |
|---|---|---|
| 1 | 196 kills, a score of 200 | 294 kills, a score of 294 |
| 2 | 264 kills, 265 | 274 kills, 274 |
| 3 | 267 kills, 281 | 275 kills, 275 |

The batch was counted twice in all three runs. After the fix the saver reread as often, MySQL
skipped 30 duplicates over the three runs (by `INSERT IGNORE` warnings), and scores matched kills.
Trade records had their own ids from the start ([Saving players](saving.md#guild-wars)).

### What changed

- Redis answers a call within 250 ms, and MySQL a read or write within 3 s, connecting within 1 s, or
  the call fails. After a timeout the store is skipped for a moment, 1 s for Redis and 5 s for MySQL,
  which limits a tick to one Redis timeout a second and MySQL work to one timeout per 5 s. A
  connection that timed out is discarded, because its late reply could arrive as the answer to
  another command (`server/redis.h`, `server/database.h`).
- A world more than a second behind drops the ticks it missed instead of replaying a stall back to
  back at many times the speed, which hid it from the indicator (`NextTick`, `server/tick.h`).
- The saver keeps a batch in Redis until MySQL has it, and the next flush restores one a dead saver
  held ([Saving players](saving.md)).
- A trade Redis can't save is called off. Both sides leave unsaved and return with what Redis has,
  both bags from before or both from after.
- A login gives up after 5 s, and the bots count theirs by result from outside.
- The login server falls back to the worlds it listed in the last half minute when Consul doesn't
  answer.
- From episode 92, a war kill has its own id and is a row in MySQL, which a reread batch inserts
  once, as with trade records.

### Known, and not fixed yet

- A join loads the player from MySQL on the world thread between ticks, which lets a slow MySQL hold
  the world outside the tick indicator.
- A handover's hundred simultaneous hellos hold the next instance's thread for about a second
  (episode 87), also outside the indicator.
- Redis is a single point of failure for all worlds, and an outage longer than a lease's ten seconds
  drops all players of all occupied worlds, fixes included.
- A login reply saying the server couldn't answer looks like a refusal to the bots and the red-team
  client, which then try to create the account and are told the name is taken.
- Players dropped raise no alert, and Prometheus, Alertmanager, Loki and Alloy are unmonitored, each
  able to go down silently.
- Backups are missing, which rules out a restore drill.
- A session's outbox is unbounded, which lets a client that stops reading grow the world's memory.

The [postmortem](postmortems/2026-11-18-a-redis-pause-dropped-everyone-in-ember.md) has some of these as its open action items.

## What we do of the SRE book, and what we don't

Google's [Site Reliability Engineering](https://sre.google/sre-book/table-of-contents/) supplies
this page's terms. It is written for a large company with many services and on-call teams, and
nanoMMO has one maintainer and one server. Status by chapter, as of episode 89.

| Chapters | What it's about | What we have | What we don't |
|---|---|---|---|
| 3, Embracing Risk. 4, Service Level Objectives | Reliability as a number | Three SLOs with error budgets (episode 88). Earlier deliberate risks, such as dropping players whose lease ran out ([0031](decisions/0031-a-character-is-leased-to-one-instance-at-a-time.md)) | An agreement with players, the goals being our own |
| 5, Eliminating Toil. 7, The Evolution of Automation at Google | Automating manual work | `scripts/deploy.sh` and `scripts/release.sh` (episode 19), `scripts/handover.sh` (36), deploying on push (37), `scripts/doctor.sh` (65), the Dependencies workflow, Flyway (18), `tools/bench/chaos.sh` (88) | Manual rollback ([Deployment](deployment.md)), manual renewal of runner tokens and certificates |
| 6, Monitoring Distributed Systems. 10, Practical Alerting | The four golden signals, alerting on symptoms | Latency (ticks, saves, stories, logins, bots' world age), traffic (messages, bytes, players), errors (stderr in Loki, refused chat and stories, failed logins), saturation as ticks a second out of 20. Symptom alerts (`WorldFallingBehind`, `ItemsDuplicated`, burn rates), promtool tests in CI, logs, profiles, traces. Prometheus descends from chapter 10's Borgmon | Memory or CPU metrics of our binaries, Redis or MySQL exporters, monitoring of Prometheus, Alertmanager, Loki and Alloy, runbooks |
| 8, Release Engineering | Builds you can repeat, from pinned inputs | Pinned dependencies and image tags, builds and tests in Docker ([0004](decisions/0004-build-test-and-check-in-docker.md)), sanitizers, fuzzers and clang-tidy (28), versions and a changelog ([0020](decisions/0020-one-version-for-the-whole-game.md)) | Images are rebuilt on the server, which runs binaries other than those CI tested |
| 9, Simplicity | Less code, fewer moving parts | One thread for a world ([0008](decisions/0008-one-thread-for-the-world.md)), one server ([0016](decisions/0016-deploy-with-compose-to-one-server.md)), decision records | |
| 11, Being On-Call. 13, Emergency Response. 14, Managing Incidents. 16, Tracking Outages | People who answer, and how | Alertmanager mails all alerts to `oncall@nanommo.example`. The objectives' alerts carry a severity, page or ticket | Routing on severity. Mail goes to Mailpit unless `smtp_smarthost` is set, which pages nobody. One maintainer, without rotation, incident roles or an outage log. A chaos experiment is chapter 13's "test-induced emergency" |
| 12, Effective Troubleshooting | Hypotheses, tested | Tracy and perf (8), Pyroscope, logs beside metrics, traces (87), the red-team client (72) | |
| 15, Postmortem Culture: Learning from Failure | Writing it down, blamelessly | [Postmortems](postmortems/README.md), from episode 89, after the book's Appendix D | One so far |
| 17, Testing for Reliability | Tests up to disaster tests | Unit tests, the servers' tests against real MySQL and Redis (29), the load test (46), netem (9, 68), the red-team client, config tests (promtool, Loki's and Alloy's), and chaos experiments (88) | Runs by hand in staging, not continuously |
| 19, Load Balancing at the Frontend. 20, in the Datacenter | Spreading players over servers | Worlds as shards a player picks (21), dungeon copies (38) | One machine |
| 21, Handling Overload | Saying no before falling over | Token buckets on chat, stories, items, guilds and duels, input queue caps, 64-kilobyte frames, each player sent what's near them | Admission control (a world takes whoever joins), a bounded session outbox |
| 22, Addressing Cascading Failures | Deadlines, failing fast, backing off | Consul on its own thread with timeouts, the storyteller's timeouts, the gateway's stale list. From episode 88, bots that back off with jitter, and from 89, timeouts on Redis and MySQL, failing fast after one, and a login deadline | A join still loads the player on the tick thread. Redis is shared by all |
| 23, Managing Critical State: Distributed Consensus for Reliability | Agreeing on who owns what | Leases with fencing numbers ([0031](decisions/0031-a-character-is-leased-to-one-instance-at-a-time.md)) | One Redis saving to disk once a second, which lets a fencing number go back after a crash. Consul in development mode, in memory |
| 24, Distributed Periodic Scheduling with Cron. 25, Data Processing Pipelines | Jobs that must run, and must finish | The saver and the recorder, from episode 88 the saves' freshness as an SLO, and from 89 a saver that keeps its batch until MySQL has it | |
| 26, Data Integrity: What You Read Is What You Wrote | Not losing or corrupting data | MySQL as the truth ([0010](decisions/0010-mysql-as-the-source-of-truth.md)), transactions ([0028](decisions/0028-a-trade-is-checked-against-the-bags-and-saved-as-one.md)), serials and `ItemsDuplicated`, trades recorded once | Backups, and with them a restore drill. MySQL, Redis and ClickHouse are volumes on one disk |
| 27, Reliable Product Launches at Scale. Appendix E | Launching carefully | The version rule, handovers without downtime (36) | A canary (a deploy hands all worlds over in turn, leaving no time to compare), a launch checklist |
| 28 to 32, Management | Teams | The getting-started page and the decisions | Mostly not ours, with one maintainer |
| Appendix A, Availability Table | What a number of nines allows | 99.9% of 30 days is 43.2 minutes, the source of the ticks' and saves' budgets | |
| Appendix D, Example Postmortem | A postmortem to copy | [The template](postmortems/template.md) | |
