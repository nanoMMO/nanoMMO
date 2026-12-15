# 53. Campus Martius's standards' bosses are EnTT entities, with the monsters' ids

## Status

Accepted

## Context

Episode 104 gives Campus Martius four standards, each held by a boss, which the faction that beats
it takes, and whose next boss then fights for that faction
([0054](0054-a-standard-goes-to-the-faction-that-hurt-its-boss-most-and-a-guardian-holds-it-for-them.md)).
That's a new kind of thing in the world, a boss like the Bone Colossus
([0036](0036-a-boss-fights-who-hurt-it-most-and-shares-its-death.md)), with a standard, a side and
a tally of each faction's damage besides.

Until then, each kind of thing in a `World` was a struct with everything it might need, in a map by
id, `players_`, `monsters_` and `npcs_` (`server/world/world.h`). Veloren, which we compared ours with,
keeps its game's state in an entity component system, specs, where an entity is an id and each of
its parts is a component in a storage of its own, and a system runs over the entities that have
the components it asks for. Its book has our layout as the "traditional" way that an ECS takes
further. Adrian chose to try one for the new kinds first, with EnTT, and to leave the players and
the monsters as they are, until it's proved itself.

## Decision

- EnTT, version 4.0.0, from GitHub, pinned by its hash, as the other libraries are
  (`CMakeLists.txt`, [Versions and dependencies](../releases.md#dependencies)). It's MIT, as the game
  is, headers alone, and needs C++20, and the world's rules take it (`nanommo_world`), so the
  offline client's and the browser's builds compile it too.
- The battle land's world has a `Field` (`server/world/field.h`), its units in a registry of their own,
  which nothing else has, so the open world's lands and the offline client's pay nothing for it.
- A standard's boss is an entity made of components, the `Monster` its kind makes, the world's own
  boss whole, with its threat, skills and phases, the standard it `Holds`, the `Side` it fights for,
  none for a warden and a faction's for a guardian, its `Contest`, what each faction's blows have
  taken from it, and its `Unit`, the id the clients know it by. A fallen one is `Fallen` too.
- Each tick, the world's own code runs over them as systems. A player's blow that reaches one goes
  to `Wound`, `Settle` gives a standard whose boss fell to the faction that took the most and
  raises its next boss, and each boss thinks every tick through the monsters' own `Act`, among the
  players its side fights, as the world's bosses do.
- A unit's id comes from the same count as the world's monsters' ids, so no unit has a monster's
  id, and it goes to the clients as a monster, with the monsters' key in what the server
  remembers each client has. The entity never leaves the server.

## Alternatives considered

- Another map in `World`, of a struct for a standard's boss with a `Monster` in it, as the players
  and the monsters are. It's the least new code, and nothing to fetch, but each new kind would be
  another struct and another loop through the world's steps, which is what Adrian wanted to try
  doing another way.
- The bosses in `monsters_`, with a faction and a standard added to `Monster`. Every monster in the
  game would carry fields that four use, and every loop over the monsters would ask which they are.
- A third kind of unit on the wire, with keys of their own in what the server remembers. The client
  would need lists of their own in a world, for those still and those held back, and a way to draw,
  pick and frame them, where as monsters it has all of that.
- flecs, or an ECS of our own. Not weighed, as Adrian chose EnTT.

## Consequences

- A `World` can't be copied, as EnTT's registry can't, so the world's fuzzer makes a world for each
  input, on an island and paths it makes once. Nothing else copied one.
- A unit is found by its id in two places now, the world's monsters and the field, so a player's
  run up to what they picked and their skill's check that something's picked look in both.
- The clients know nothing of the entities, and nothing in the protocol is new for them but
  who holds each standard.
