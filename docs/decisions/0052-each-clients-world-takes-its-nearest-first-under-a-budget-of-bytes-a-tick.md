# 52. Each client's world takes its nearest first, under a budget of bytes a tick

## Status

Accepted

## Context

Until episode 103, each world carried each player everything near them that had changed since the
world their client had, whole, however many datagrams that came to
([0017](0017-send-each-player-what-is-near-them.md), [0024](0024-leave-out-what-has-not-changed.md)).
Spread bots walk all the time, and the monsters they meet fight, so nearly every piece changes every
tick, and leaving out what hasn't changed saves little in a crowd that moves. A player 90 metres
off cost a client as much as one beside them.

Episode 102 left the server at 20 ticks a second up to 900 bots, on an Apple M4 Pro with the bots on
the same machine. At 1,200, Tracy had sending the datagrams at 39 milliseconds of a 72 ms tick, and
the server sent 186 MB a second. With 500, each client got 195 KB a second, over twice the 94 KB a
second decision 17 measured at 500 in episode 20, before each client's world was its own.

Ryzom Core's frontend works to a budget instead. Each cycle, the priority of each thing a player can
see grows by ten thousand over its distance in millimetres, and the client's datagram is filled in
order of priority until its bytes run out, 332 a cycle at 10 cycles a second, and what's sent starts
again from nothing (`ryzom/server/src/frontend_service/vision_array.h`, `updatePrio`, and
`fe_send_sub.cpp`, at 7cd2275d). Olivier Cado wrote it at Nevrax in 2002. Episode 103 took it.

## Decision

- Each client's world takes at most 2,400 bytes a tick of players and monsters whole (`kBudget`, in
  `server/net/budget.h`), two datagrams' worth, 48 KB a second. The ids, the client's own part in each
  datagram and the NPCs, once a second, don't count.
- Each tick a piece waits, one the client doesn't have as it is or whose name is due, its priority
  grows by ten thousand over its distance from the player in millimetres, from a tenth of a metre
  (`Growth`). A piece that goes whole, or that the client has as it is, starts again from nothing.
  The most owed go first, until the budget's spent, and the last can take it over, so that no piece
  is too big to ever go. With room for all, they all go, in no order.
- What's in the player's fight goes whatever the budget, and counts against it first. That's their
  own unit, the monster and the player they've picked, a monster whose prey they are and a player
  who's picked them, and a monster using a skill whose shape, its size from it, reaches them.
- What the budget holds back goes by its id, in `World.held_players` and `World.held_monsters`, which
  the client keeps as it has them, as it does `still_players` and `still_monsters`, so nobody's
  taken for gone. It isn't counted as sent. `Remembered` marks it held, and the client doesn't have
  it until it next goes whole. The ids go first in the world, in pieces of 128 at most
  (`kMostIds`), so that each fits a datagram.
- A piece goes with its name, level and looks, or its kind, the first time it goes whole after each
  full world, once a second (`kFullEvery`), and the first time it goes to a client at all. Each
  player and monster is serialized with its name and without, and hashed without.
- The client draws each player and monster between the last world it came in at or before the
  moment it draws, and the first after, and leaves those held back out of each world's snapshot. One
  held back is carried on the way it was going for up to half a second past its last world
  (`Interpolation::kMostHeld`).

## Alternatives considered

- Every changed piece whole, however many datagrams, as before.
- Ryzom's client's way of drawing what's sent less often. Each thing walks to its newest place over
  the time it expects until the next, the 80th percentile of its last 25 (`network_connection.cpp`),
  so far things are drawn further in the past, smoothly and without going past where they turned.
  That changes [decision 23](0023-draw-everyone-else-in-the-past.md) for some units, a unit's delay
  shrinks as it comes nearer, so it would speed up to catch up, and each needs a history of its own.
  Carrying one on is decision 23's own rule for a world that's lost, with a longer limit.
- Putting what's held back in the still lists. The client keeps both alike, but it has to tell one
  that stands where it is from one that's moved and not been sent, to draw it.
- Names with every twentieth world, as before. Most pieces in that world would be held back, and a
  unit new to the client could wait seconds for its name, its looks or its kind.
- 1,200 bytes, and 3,600. From a model of the rule, with 420 units in view, about 1,200 spread bots,
  1,200 bytes gives those within 10 metres 11 worlds a second and those at 35 to 50 metres 2, and
  3,600 bytes saves too little at 400 bots, where a client got 8.5 KB a tick.
- Sending only the fields that changed in a piece, or compressing it, as Ryzom's properties are a
  few bytes each. Not weighed, as it's a change of the wire format, and the budget comes first.

## Consequences

- With 500 bots spread over the island, on an Apple M4 Pro with the bots on the same machine, each
  client gets 63 KB a second, where it got 170, under the 94 decision 17 measured at 500. At 1,200, a
  world is 3.2 KB where it was 11.9, the server sends 61 MB a second where it sent 177, and it keeps
  15.6 ticks a second where it kept 12.4, the tick's p99 75 ms where it was 192
  ([Benchmarking](../benchmarking.md#what-the-budget-saves)).
- The choice costs about what the datagrams it saves did. Finding what each client has, with the
  budget's choice in it, takes 22 ms of the tick at 1,200, where it took 6.5, and the server keeps its
  20 ticks a second up to 900 bots, as before. With 100 bots, where it holds back little, the tick
  is 0.6 ms higher. Making the choice cheaper is the next thing for the tick.
- Those in the player's fight go every tick, as they did. By the model of the rule, with 420 units
  in view those within 10 metres do too, those at 35 to 50 metres go 4 times a second, and those
  past 70 twice. Those far off walk on between their worlds, and go past where they turned or
  stopped by up to half a second's walk before sliding back, 50 metres off and further, in the fog.
- The ids still go for everyone in view each tick, about two bytes each, since a client takes anyone
  missing from a world that came whole for gone. Sending who's gone, rather than who's still there,
  would save most of them.
- Names come with a unit's first world whole, where they could wait a second, and the world after a
  full one no longer sends everything whole again.
- The budget is one constant, and each client gets the same. A player on a slow link, or a phone,
  would want a smaller one, which the client could ask for.
