# 70. A structure brings its own floors, and a land holds several

## Status

Accepted

## Context

[Decision 67](0067-a-place-has-a-storey-and-a-step-finds-the-floor-it-lands-on.md) gave a land with a
castle floors above the ground, as one plan over one grid. A bridge over a river needs the same, a deck
that a player walks on while somebody else wades under it, and islands in the sky need it as well. These
structures are small and far apart in lands where players otherwise walk on the ground, and those lands
should keep their walking to the millimeter, their traffic and the cost of their paths.

## Decision

- **A plan describes one structure.** `StoreyPlan` holds the floors, walls and doorways of a castle, a
  bridge or an island, together with the places at ground level where one walks in (`ways_in`). A land's
  shape has a list of plans, and `Storeys` builds a site from each, with bounds and a grid of cells that
  cover that structure alone.
- **A floor has a shape and a slope of its choice.** Besides the rectangle and the ring sector a floor can
  be a polygon (`outline`), and its height can follow a line in a direction, given as evenly spaced heights
  (`Rise::kAlong` with `profile`). A ramp takes two heights, an arch more. A box that blocks can be turned
  as well (`Obstacle::along`), which gives a rail beside such a deck.
- **Sites overlap where their storeys differ.** An island over a bridge takes another storey than the
  deck. All sites together answer what `Terrain` asks, and a place outside of all bounds is answered by a
  comparison with each site's bounds.
- **The rules for storeys hold near a site.** Steps go in parts of 25 cm within a site's bounds, places are
  rounded to centimeters within 4 m of them, and a monster's hunt looks for a path within 40 m. The rest
  of the land walks as a land with the ground alone. Rounding starts before the bounds because a client
  otherwise walks in from a place that differs from the server's by a few millimeters.
- **Paths treat a structure with several ways in as a crossing.** `Paths` works out the way between each
  pair of a site's ways in once, on that site's grid of half a meter. The search over the ground then has
  these ways as edges with a length, beside the steps from square to square. A structure with one way in,
  or none, is searched when a path starts or ends in it.

## Alternatives considered

- One grid over the whole land, which is what the castle's code would have done with a bridge at each end
  of the river. Most of its cells would be empty, and all walkers of the land would follow the rules of a
  castle.
- A bridge as raised ground, a dam in the height field. It takes no code, and the river would end at it.
- Bridges as a kind of their own in the terrain, with a height function and a rail. It would be less code
  than a general floor, and the islands in the sky would need the same again.
- The ground and all storeys in one graph for the paths. A crossing leaves the search on the ground as
  small as it was, since a deck that isn't on the way costs an edge.

## Consequences

- A new structure is a plan in `IslandShape::storeys`, or a shape of its own that the terrain turns into
  one, as it does with bridges. Walking, prediction, paths, sight, fights, rain and the camera follow.
- Two structures on the same storey have to stay apart, which their checks in `common/content` look after.
- A site's `ways_in` need open ground under them, which holds for a castle's yard and a leveled bank and
  has to be thought of for something that stands on a slope.
