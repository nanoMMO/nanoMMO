# 69. Loot lies on the ground in the world's memory, and goes to clients over TLS when it changes

## Status

Accepted

## Context

Until 0.118.62 a kill put the items and gold in the bag of whoever landed the last blow, in the same
tick, and what didn't fit was left as items on the ground. Players throw items from their bags as well.
The server sent all of these to the clients nearby once a second, in `World.ground`, without an
owner, and the client drew a brass cube for each.

On 23 December 2026 the loot moved to the ground, for players to pick up. A hundred bots that hunt in a
town's surroundings leave several drops a second, which are taken seconds later, and an item with a
serial has to exist once through all of it.

## Decision

A drop is an entry of `Drops` (`server/world/drops.h`) in the world of the land it lies in, with an id, a position
with a storey, a stack or gold, an owner, and the times when it fell and when it goes.

- The memory of the world is the one place it is kept. A drop that nobody took is lost when the server
  stops or hands the land over, up to three minutes after the kill.
- Taking one is a call on the thread of the world, which removes it from the ground and puts it in the
  bag, and the bag is saved at the end of the tick as after a purchase. The second of two takers in a
  tick finds no drop.
- An item thrown from a bag stays reserved for the thrower until the bag without it is saved. Before
  this, another player could save a bag with the item while the save of the thrower failed, which left
  the item in both bags.
- A client gets a drop once, over TLS, as the drop falls or as the cell comes into view, and once more
  when it goes (`World.drops`). A client from before that, whose `Hello` lacks `drops`, still gets
  `World.ground` once a second.
- The client works out the hop from the monster to the place from the server, and the flight to the
  player who took it, without rigid bodies.
- A land holds up to 500 drops (`Drops::kMost`), and the oldest goes as one more falls.

## Alternatives considered

- **Units in the UDP worlds, as monsters are.** A world is resent until it is acknowledged and is
  chosen anew each tick under a budget of bytes. A unit that stands still costs few bytes there, and
  it still costs the comparison with what each client has, for 500 drops and a hundred clients 20 times
  a second. A drop changes twice in all, which suits a channel that delivers in order.
- **Drops saved in Redis or MySQL.** A drop would then outlive a restart, for two writes per kill and
  for a transaction between the ground and the bag, which has to stay correct across two instances. The
  loss it would prevent is three minutes of loot on a restart.
- **Rigid bodies from Jolt** ([0068](0068-pieces-that-fall-off-monsters-are-rigid-bodies-in-jolt-physics-which-the-client-runs-for-show.md)).
  A drop has to come to rest where the server has it, since the server checks the distance to it, and a
  body that rolls ends somewhere else on each client.
- **Loot that flies into the bag of whoever walks near.** It saves a key press, and picking up without
  a choice is what this change ends.

## Consequences

- The clients and the servers have to be updated together for the new loot. An old client sees the drops
  as cubes and picks them up one by one.
- An event of loot is recorded when a player takes the item, where it was at the kill before.
- A player with a full bag loses less, since the item waits for three minutes.
- Bots of `tools/bot` have to walk to what they earned (`Gathering`, `tools/bot/gather.h`), and a crowd of
  them leaves drops around it while it moves on.
