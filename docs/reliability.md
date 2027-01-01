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
(`NextTick`, `server/world/tick.h`). Before episode 89 it replayed them back to back, which scored a
twelve-second freeze as one missed tick.

### The rules

The `slos` group in `monitoring/alerts.yml` records the failure share of each indicator at a 30 s
interval, per world for the ticks over the last minute, and from those over 5 min, 30 min, 1 h, 6 h
and 3 d (`world:nanommo_tick_errors:ratio_rate5m` and so on), with the same windows for logins and
saves. Since `rate()` divides by its whole window, a fresh Prometheus would read its first minutes
as nearly all ticks missed, which is why a world's minute counts once it has a minute of samples and
a longer window once Prometheus has watched half of it.

The share $\varepsilon$ of failures is computed differently for each indicator. A world owes 20 ticks a second, and the
missing ones fail as the late ones do. The minimum is for a handover, in which two instances tick.

$$
\varepsilon_\text{ticks} = 1 - \min\left( 1,\; \frac{\text{rate}_{1\text{ min}}(\text{ticks within 50 ms})}{20} \right)
$$

$$
\varepsilon_\text{logins} = 1 - \frac{\text{rate}_w(\text{logins answered within 5 s})}{\text{rate}_w(\text{all logins})}
$$

$\varepsilon_\text{saves}$ is 1 while the last good flush is over 30 s old or the saver is down, and 0 otherwise. For ticks and
saves, the share over a longer window $w$ is the mean of those recorded in it. The monitoring page has the formula of
[`rate`](monitoring.md#what-the-panels-compute).

### Alerts on how fast a budget burns

With an objective $O$, the budget is the share $1 - O$ of the events. The burn rate $b$ of a window compares its share of
failures $\varepsilon$ with that, and a window of $w$ hours at that rate spends the share $m$ of a month of 720 hours.

$$
b = \frac{\varepsilon}{1 - O} \qquad m = \frac{b\, w}{720}
$$

A burn rate of 1 spends a month's budget in the month, and 14.4 in two days. As in the SRE
Workbook, chapter 5, "Alerting on SLOs", alerts pair a long window with one a twelfth as long, which
fires on real burning and clears soon after it stops.

| Alert | Severity | Burn rate | Over | Spends of the month's budget |
|---|---|---|---|---|
| `TicksBurningBudget`, `LoginsBurningBudget`, `SavesBurningBudget` | page | 14.4 | an hour, and the last five minutes | 2% in the hour |
| the same | page | 6 | six hours, and the last 30 minutes | 5% in the six hours |
| `TicksDrainingBudget` | ticket | 1 | three days, and the last six hours | 10% in the three days |

- When failures start at a steady share $\varepsilon$, a window of $w$ passes the burn rate $b$ after the time $t$.

$$
t = w\, \frac{b\, (1 - O)}{\varepsilon}
$$

- A world that stops has $\varepsilon = 1$, and passes 14.4 after 4 s over five minutes and after 52 s over the hour. The alert
  needs both, and fires within two minutes, since the ticks are averaged over a minute first.
- A freeze of 10 s is a burn rate of 33 over five minutes and of 2.8 over the hour, and pages nobody (one of six
  seconds is checked in `alerts_test.yml`).
- The logins' alert needs ten logins in the hour, fewer being indistinguishable from bad luck.
- An alert's value is its burn rate and its severity a label. Alertmanager mails all to one address
  for now.

The budget left of a month is $1 - \varepsilon_{30\text{ d}} / (1 - O)$, which is below 0 once it is overspent. For ticks and
saves, days without measurements count as good.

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
| A trade while Redis is down, for 1.1 s | Giver and taker both kept the sword. One serial in two bags in MySQL, twice out of twice, `ItemsDuplicated` fired | Called off. The save failed, both were dropped unsaved and returned with their sword. No duplicate serial |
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
Trade records had ids from the start ([Saving players](saving.md#guild-wars)).

### What changed

- Redis answers a call within 250 ms, and MySQL a read or write within 3 s, connecting within 1 s, or
  the call fails. After a timeout the store is skipped for a moment, 1 s for Redis and 5 s for MySQL,
  which limits a tick to one Redis timeout a second and MySQL work to one timeout per 5 s. A
  connection that timed out is discarded, because its late reply could arrive as the answer to
  another command (`server/storage/redis.h`, `server/storage/database.h`).
- A world more than a second behind drops the ticks it missed instead of replaying a stall back to
  back at many times the speed, which hid it from the indicator (`NextTick`, `server/world/tick.h`).
- The saver keeps a batch in Redis until MySQL has it, and the next flush restores one a dead saver
  held ([Saving players](saving.md)).
- A trade Redis can't save is called off. Both sides leave unsaved and return with what Redis has,
  both bags from before or both from after.
- A login gives up after 5 s, and the bots count theirs by result from outside.
- The login server falls back to the worlds it listed in the last half minute when Consul doesn't
  answer.
- From episode 92, a war kill has an id and is a row in MySQL, which a reread batch inserts
  once, as with trade records.
- From 0.118.20, a session lets its client go once over a megabyte waits in its outbox, which had no
  bound before ([Networking](networking.md#a-client-that-stops-reading)).
- From 0.118.64, a dedicated thread runs the calls to MySQL and the logins, which lets a world tick on while
  MySQL is slow or away ([Decision 71](decisions/0071-mysql-and-the-logins-on-a-thread-beside-the-tick.md)).

### Known, and not fixed yet

- The tick waits on Redis for its saves, its leases and its events, up to 250 ms a second while Redis is
  away.
- An instance that stops in the middle of a login leaves the lease behind, which keeps that player out
  until it runs out after ten seconds.
- Redis is a single point of failure for all worlds, and an outage longer than a lease's ten seconds
  drops all players of all occupied worlds, fixes included.
- A login reply saying the server couldn't answer looks like a refusal to the bots and the red-team
  client, which then try to create the account and are told the name is taken.
- Players dropped raise no alert, and Prometheus, Alertmanager, Loki and Alloy are unmonitored, each
  able to go down silently.
- Backups are missing, which rules out a restore drill.

The [postmortem](postmortems/2026-11-18-a-redis-pause-dropped-everyone-in-ember.md) has some of these as its open action items.
