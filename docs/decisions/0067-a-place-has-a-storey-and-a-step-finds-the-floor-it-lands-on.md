# 67. A place has a storey, and a step finds the floor it lands on

## Status

Accepted

## Context

The server knows a place by its x and z, and one height goes with them, `Terrain::Height`, which each
machine works out alike from the seed. Walking, prediction, paths, blows, interest and the wire rest on
that. A castle with four floors, towers and a stair that turns over its own foot has several places at
one x and z, and a blow on the first floor would land on whoever stands in the cellar under it.

Most lands have the ground alone, and they send 20 worlds a second to each player from a budget of
bytes. The castle has to leave their traffic and their walking as they were, and a client or a content
file from before it should go on working where a land has the ground alone.

## Decision

- **A place gets a storey.** `Position` in `common/terrain/coordinate.h`, `Player`, `Monster` and `Npc`
  have a small signed integer beside x and z. It's 0 on the ground, 1 and up for the floors over it, and
  -1 for a cellar. The height stays out of the wire and out of memory, since the storey with x and z
  gives it to both sides, as x and z give the height of the ground.
- **Storey 0 is the ground.** `Terrain::Height(x, z)` stays what it was. A land with a castle holds
  `Storeys` (`common/terrain/storeys.h`), made of floors, walls and doorways. A floor belongs to a storey
  and is a rectangle or part of a ring, flat, sloping or winding, which makes a stair a floor whose
  height goes by its place. A storey has one floor at most at a place, and a turn of a spiral stair
  belongs to the storey it leads up to.
- **A step finds its floor.** Of the floors at the place a step ends, `Walk` takes the one nearest in
  height to the walker's feet, within 0.6 m (`Storeys::kStep`), and the storey changes where that floor
  is another storey's. A stair joins two storeys because its ends meet their floors, and an edge
  without a floor in reach stops the walker as a wall does.
- **Walls have a foot and a top.** A wall blocks the storeys whose walkers it's tall enough to meet, and
  a doorway cuts through the walls it crosses for those whose floor is at its sill. The client builds the
  castle's meshes from the same plan (`common/content/castle.h`), which keeps what blocks and what
  shows the same.
- **The same code predicts.** The client calls the server's `Walk` with the storey the server last sent,
  and gets the storey after a step together with the place. Both round a player's place in a land with
  storeys to whole centimeters after each tick (`RoundOff` in `server/world/walking.h`), as that's what
  the wire carries. A client that started a few millimeters off could pass a doorpost that stops the
  server's player, and be half a meter away four ticks later.
- **In reach means past no floor and no wall.** Two places in reach by x and z also have to be on one
  storey or within 2 m in height (`Terrain::Meets`), which lets a fight go on across the foot of a stair
  and stops it at a ceiling. A wall between the two stops it as well, unless a doorway is in line. Blows,
  skills, monsters' sight, talk, trades, duels and picking up all ask this one question.
- **Paths know the stairs.** `Paths` keeps its grid of 1 m squares for the ground and adds one of half a
  meter for the storeys of a castle, where two squares are neighbors when a step leads from one to the
  other.
- **The wire has one more field.** `sint32 storey` in the messages for a player, a monster, an NPC, an
  item on the ground and a position is left out at 0, as proto3 does, and takes two or three bytes
  on a floor. It belongs to the part of a unit that says where it is, which travels apart from the rest.
  A unit whose place alone changed has its storey in its gait, over the 256 steps of the yaw (`PackGait`
  in `common/protocol/parts.h`), where it takes no room on the ground and a client from before it reads
  whole turns.
- **The storey isn't saved.** A player who comes back stands on the ground at their x and z, or on the
  lowest floor there where the ground is closed (`Terrain::Standing`), which leaves the database as it
  was.

## Alternatives considered

- A height in centimeters beside x and z. It takes two or three bytes for a unit on a hill, in all
  lands, and both sides would have to agree on it to the millimeter after each step on a slope. A walker's
  height is always the height of a floor, which makes the floor's number the whole of the information.
- The floors laid out side by side in the land's x and z, as a map book has them, with a jump in place at
  the stairs. The server would stay flat, and the floors would be out of each other's reach for free. Two
  players a step apart on a stair would be a hundred meters apart to the server, though, and
  whoever stands on a balcony wouldn't be sent the courtyard under it.
- A land per floor, with gates between them. It has the same trouble, with a loading screen at the stairs.
- Links in the plan, such as "this line leads from storey 1 to storey 2". A stair, a ramp or a bridge then
  needs its line drawn in the right place, where a mistake drops a player through a floor or stops them on
  a stair. Finding the floor by its height is one rule for all of them.
- Collision with the meshes, through a physics engine. It would be another library in the server and
  the client, which would have to agree to the bit across compilers for the prediction to hold.

## Consequences

- Terrain, storage and the wire keep x and z as they were, and code that ignores storeys is right in the
  lands without them. In a castle such code means the ground, which is why `Walk` takes the storey as a
  parameter.
- A storey can't have two floors at one place. A mezzanine is a storey of its own, and a storey's number
  names a floor more than it counts them.
- A walker stands on a floor at all times. Falling off a wall, jumping and flying between floors would need
  the height that this leaves out.
- Players are still sent those near them by x and z on all storeys, since a player on the wall walk sees
  the courtyard.
