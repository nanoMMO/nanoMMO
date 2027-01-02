# 66. A unit's place goes apart from the rest of it, and a world is the changes alone

## Status

Accepted

## Context

In December 2026 a stream played with 106 bots round one player. Each client got 45 to 55 KB a second
in three or four datagrams a world, at the budget of decision
[52](0052-each-clients-world-takes-its-nearest-first-under-a-budget-of-bytes-a-tick.md), and 47 of 150
units a world waited their turn. A unit that walked went whole each tick, 35 bytes or so of which 7
said something new. All units near a player that hadn't changed, and all that waited, cost an id of
two bytes per tick. With 500 bots in a field of 70 m, the budget reached 33 units a tick, and a third
of what a client drew moved at the wrong speed (`tools/bench/network`, in
[Benchmarking](../benchmarking.md#what-a-crowd-costs-and-how-it-looks)).

Everyone else was drawn 100 ms in the past
([23](0023-draw-everyone-else-in-the-past.md)), whatever the link.

## Decision

- A unit has three parts that are hashed separately, which are the place, the name with what rarely
  changes, and the rest. A unit whose place alone changed goes as four packed numbers in
  `World.moved_players` or `World.moved_monsters`.
- Once the client has a world from the client's copy of the land, the server sends changes alone
  (`World.changes`), and says who is gone in place of who is still there.
- The client says which of the last worlds came whole (`Input.seen` and `Input.seen_before`), and the
  server keeps, in 32 bits per part, which of the last 32 worlds had it (`Remembered`). A name or the
  rest goes once and again when the world with it is lost, a place until a world with it has come.
- Under the budget, places go first for three quarters of the room, and then whole units.
- A client says it takes these worlds in `Hello.changes`. One that doesn't gets worlds as before.
- The client draws everyone else 60 to 150 ms in the past, by how evenly the worlds come, and the
  drawing clock goes at most 5% faster or slower while it changes over.

## Alternatives considered

- Places as differences from the ones in a world the client has. By an estimate it would save 1.5 of a
  place's 7 bytes, for a history of places on both sides that has to agree.
- Places packed by bits. By an estimate it would save 13% of a moved unit, for bytes that protobuf
  can't read.
- Taking the newest world alone as acknowledged, as before. A part sent in one world and left out of
  the next then didn't count as having come, and with a round trip of 50 ms the server sent whole
  units again until it had used up the budget.
- Several datagrams to a system call with `sendmmsg`. It wasn't measured, as it is for Linux alone,
  and a world in one datagram where it took three or four has most of what it would save.
- A fixed delay of 60 ms, which wasn't measured. A lost world leaves 100 ms between the two around it,
  which the client would have to bridge with a guess each time.

## Consequences

- With 106 bots, each client gets 18 KB a second in one datagram a world, none wait, and the server
  chooses in a third of the time. With 500 it gets 57 KB, and the speeds drawn wrong go from 32% to
  under 1%.
- A lost datagram is now often a whole world, where it was a third of one. The next world has the
  places again, and the loss shows as little as before in the benchmark.
- A client that says it has a world it doesn't have draws units wrong on that screen alone.
- A new field of a unit has to go in one of the three parts (`server/net/serialized.cc`). It's in the
  rest unless it's taken out.
- A bot or a tool that reads datagrams with separate code no longer finds all units in each of them, and
  reads them from `Parts`.
