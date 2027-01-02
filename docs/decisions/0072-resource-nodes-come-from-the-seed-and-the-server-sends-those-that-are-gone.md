# 72. Resource nodes come from the seed of the land, and the server sends those that are gone

## Status

Accepted

## Context

Until 0.118.68 the crystals and the flowers of the lands were scenery, which the client alone placed.
On 27 December 2026 some of them became resources that players harvest for materials
([Harvesting](../crafting.md#harvesting)). The server then has to know where they stand, since it checks
the distance to a node and gives out the items.

There are many of them. The Meadows of seed 1 have 229 crystals of quartz and 1,057 foxgloves, and the
Ashlands have 7,509 fire lilies. A handful of them are harvested at a time.

## Decision

- The rule that places a plant is in `common/content/scatter.h`, and the server and the client run the same
  code over the seed of the land and the plants of `data/world.txtpb`. `ResourceNodes` gives each plant of
  a resource an id from the square it stands on and the number of that plant among those of all lands, which
  [joined lands](../worlds.md#joined-lands) need in one world.
- The server sends the ids of the nodes that were harvested and of those that grew back, for the whole land
  and over TLS (`World.harvests`). The client draws the others where the copy it holds has them.
- The plants that a resource names are in the content hash, which stops a client with other places for them
  from logging in to a world.
- The client hides the nodes that a building, a road or a rock covers and those that thin out towards a
  joined land. The server doesn't know of either, and would let a player harvest one of those.
- What is harvested is kept in the memory of the world of the land. All nodes are back after a restart.

## Alternatives considered

- **Nodes as units of the world, as monsters are.** They would go through the budget of bytes per client
  ([0052](0052-each-clients-world-takes-its-nearest-first-under-a-budget-of-bytes-a-tick.md)) and be compared
  with what each client has at 20 times a second, for things that stand still.
- **Nodes as entries on the ground, as drops are**
  ([0069](0069-loot-lies-on-the-ground-in-the-worlds-memory-and-goes-to-clients-over-tls-when-it-changes.md)).
  A drop costs 23 bytes or more as it comes into view, and a land has thousands of nodes.
- **A list of places in the content.** Somebody would place each crystal by hand, for each island, and a
  change to the shape of an island would leave them in the air.
- **A few chosen plants of a kind, with the rest as scenery.** A player couldn't tell them apart by sight.
- **Saving the harvested nodes in Redis.** They are back within seven minutes in all cases, which is about
  what a restart takes away from the players.

## Consequences

- Where a plant grows is a rule of the game now. A change to the spacing or the drifts of a plant that is
  harvested needs the clients and the servers updated together.
- The noise and the heights have to come out the same on all machines, which the terrain already needs.
- A new resource is an entry in `data/resources.txtpb`, for a plant that is there already.
- A land that many players harvest at once sends each of them all changes, at a few bytes per node.
