# 51. Monsters think once a second far from every player, and look for players in the cells round them

## Status

Accepted

## Context

Until episode 101, `World::Step` gave every monster its turn to think every tick, 20 times a second,
whoever was near it, which meant its cooldowns, its swing or skill, and `Hunt`, whose `Spot` looked at every
player in the land for the nearest within its sight. A monster nobody's near can't spot anyone, as
its sight is a few metres and the nearest player over 64 metres off, and nobody's sent it
([0017](0017-send-each-player-what-is-near-them.md)), so all it does is rest, wander, cool down and
wait to come back.

Two of the games we compared ours with do less with theirs. Ryzom Core's AI service updates a group
of creatures every second tick while players are around it, and once in 32 ticks while none is,
staggered by the group's place in the list (`ryzom/server/src/ai_service/ai_grp_fauna.cpp` and
`ai_mgr.cpp`, at 7cd2275d). The Forgotten Server takes a monster with no target off its list of
creatures that think, until a player comes (`src/monster.cpp`, `Monster::setIdle`, at 1561fa9), and
the rest think once a second, in ten buckets of 100 milliseconds.

Episode 101 measured the monsters first, with `nanommo_monsters_thinking` and
`nanommo_monsters_duration_seconds` ([Benchmarking](../benchmarking.md#what-the-monsters-cost)).
On an Apple M4 Pro, with the bots on the same machine, 845 monsters thought in each tick with
100 bots at war in the middle of the Meadows, and took 315 microseconds, 5.1% of the tick. With 400
spread over the island, 444 took 247 µs, 0.7%, and with 10 spread, 242 took 84 µs.

## Decision

- A monster in a cell that a player's view takes in, their own cell and two each way, as `Views` has
  them (`Watched`, in `server/net/interest.h`), thinks every tick, as before.
- Any other thinks once in `World::kFarTicks` ticks, 20, a second at 20 ticks a second, on the tick
  its id gives it (`(steps + id) % 20`), so that a twentieth of them think in each.
- Each monster keeps the time since it last thought (`Monster.missed`), and gets all of it when it
  next does, so its rest, its cooldowns and its wait to come back keep the world's time. Players
  move before monsters, so one who comes near wakes a monster in that tick, and it's sent caught up.
- A boss thinks every tick, near or not, as its whole land hears it rise.
- A monster that thinks looks for a player to go for among those in its cell and the eight round it
  (`Around`), not among everyone in its land, since its sight is 8 metres at most, and a cell 32. The world
  sorts its players into cells once a step, for that and for `Watched`. Someone who's hurt it, it
  finds in its threat table, wherever they are within its leash.

## Alternatives considered

- Stopping a monster nobody's near altogether, as The Forgotten Server does. With the time it
  missed, it would still keep time, but a dead monster would wait for a player to come back, its
  land would hear a boss rise only once someone came near, and a monster left for an hour would
  take the hour in one step. Once a second costs a twentieth.
- Ryzom's way with the time, where a group that speeds up gets two ticks' time, and loses the rest of what
  it missed. Ours are timers, of rests, cooldowns and coming back, which would run slow.
- Every second tick near the players, as Ryzom does. What's near is what players see and fight, and
  a swing lands at its hit to the tick. Not weighed further.
- Each monster's distance to the nearest player, to tell near from far, which is the monsters times
  the players again. A cell answers it in one lookup each.
- Thinking less alone. Measured the same way, it took the monsters of 100 bots at war from 326 µs a
  tick to 241, and left those of 400 spread over the island at 241, from 214: the monsters that
  slept were the cheap ones, in lands with one player or none, and those near the players cost what
  they had, as each still looked at every player in the land.

## Consequences

- With 100 bots at war in the middle of the Meadows, 211 monsters think in a tick, and take 220 µs,
  3.4% of it, and with 400 spread, 152 take 149 µs, 0.5%. With 10 bots, they cost what they did,
  96 µs, since ten players are few to look at, and a monster that rests costs next to nothing. Finding the
  watched cells takes up to 50 µs, with the players spread over many of them, and `Around` makes a
  list for each monster that thinks.
- The tick didn't get faster. With 100 at war it measured 0.1 to 0.5 ms higher after, more than the
  monsters saved, and with 400 spread, 6 ms lower, as the bots don't play quite the same way twice.
  The server kept its 20 ticks a second up to 400 bots, before and after, and fell behind from 500.
- A far monster's one-second step walks it up to 1.8 metres at once, which `Walk` checks only where
  it ends, so it can pass a tree's trunk, and it comes back up to a second after its wait is over.
  It ends on ground it can walk, near its home, and nobody can see it.
- Both hold while a monster's sight and leash are well under a cell, 32 metres. The Bone Colossus's
  are 8 and 20.
- Nothing changes for the clients or in the protocol.
