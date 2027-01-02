# Castles

A land can have a castle, which is a plan in the land's entry of [the world file](world.md) with the
schema in `common/content/castle.proto`. `PlanOf` (`common/content/castle.h`) turns it into walls,
doorways, floors and stairs, which the servers walk players through and the clients build their meshes
from. Candlemere has one, a school on a crag over a lake, reached from the Meadows. The
[Crypt](dungeons.md) is another, under the ground.

![The castle of Candlemere, at the end of the bridge](screens/castle.webp)

![A player on a Griffin with the claws in the lake of Candlemere, below the castle at sunset](screens/griffin-candlemere.webp)

![The great hall of the castle in Candlemere, with long tables, candles and stained glass](screens/hall.webp)

![The great court of the castle in Candlemere, with a tree in a stone ring on the lawn](screens/courtyard.webp)

## The schema

??? note "common/content/castle.proto"

    ```protobuf
    --8<-- "common/content/castle.proto"
    ```

Lengths are in meters, x east and z south of the castle's middle, and storeys count from 0 at the
courts, up from 1 and down from -1.

| Part | What it is |
|---|---|
| `crag` | The rock it stands on, whose top is leveled for the courts, with a cliff down into a lake. The terrain takes it from `CragOf` and puts outcrops on the cliff |
| `wings` | Rectangles of rooms under a roof each, with floors, windows, buttresses, dormers and chimneys. A wing with a `hall` is one room up to the roof, whose ceiling can have a ribbed `vault` with bays of a chosen size, and one that is `wild` is a cave with a floor of rock |
| `towers` | Round, under a cone or behind battlements, with a spiral stair along the wall between the storeys `from` and `to`. With `rooms` each storey has a floor inside the stair, and without them the stair turns round an open well with a rail |
| `ramparts` | Thick walls with a walk along their tops |
| `bridge` | From the land to the gate, on arches |
| `doors` | Cut through the walls at a place and a storey, open, with wooden leaves or a portcullis. One with an `after` is shut until that many [stages](dungeons.md#stages) are cleared |
| `buried` | Puts the castle under the ground, where the client draws the rooms alone, without outer walls, roofs and the land around them |
| `partitions`, `slabs`, `steps` | Walls between rooms, galleries and holes in floors, and straight flights |
| `cloisters` | Lean-to roofs on arches along a court |
| `fittings` | What stands in the rooms and the courts, one at a time or in rows and grids. Tables, beds, statues and the like block the way with the size they show. An `AUTOMATON` has the `name` of a clockwork figure ([Automatons](world.md#automatons)), such as the bard in the great court. Players sit on a `BENCH` and a `THRONE` ([Sitting down](movement.md#sitting-down)) |
| `look` | The colors of the materials, and the share of the walls' feet with ivy on them |

Candlemere's castle is 124 m wide and 96 m deep, with four floors over a cellar in the west range and
seven towers. Six of them have a spiral stair, and the great tower has nine storeys of 6 m under a roof
of 20 m, whose tip is 74 m over the courts and 94 m over the lake.

The content checks (`CheckCastle` in `common/content/castle.cc`) refuse a plan with a crag without a
height, a size, a cliff or a shore, storeys under 3 m, a wing without floors or room between the walls, a
stair too narrow to walk on or that ends on a storey the tower doesn't have, a door too small to walk
through, and a door where no wall stands.

## Storeys

The server keeps a place as x and z, with the ground's height at each. In a castle a place also has a
storey, a small integer that is 0 on the ground, for the reasons in
[decision 67](decisions/0067-a-place-has-a-storey-and-a-step-finds-the-floor-it-lands-on.md).

- `Storeys` (`common/terrain/storeys.h`) holds the floors and walls of a land's structures. Each comes
  from a `StoreyPlan` and gets a site with bounds and a grid of 4 m cells. A castle is one of them, a
  [bridge](island.md#bridges) another, as is the [room in a house](world.md#town-buildings), and
  [decision 70](decisions/0070-a-structure-brings-its-own-floors-and-a-land-holds-several.md) has the
  reasons. The rules below hold within a site's bounds or close to them, and the rest of the land walks
  as one with the ground alone.
- A step asks the sites that overlap a square of 8 m around it, which `BoxGrid` (`common/terrain/box_grid.h`)
  lists. In the Meadows, which have 52 sites, a square has up to five. The ground plans of the buildings that
  stop a walker in a town are found in the same way.
- `Terrain::Step` takes a place and the place a step leads to, and finds the floor there nearest in
  height to the walker's feet, up to 0.6 m up or down. The storey changes where that floor belongs to
  another one, which happens at the ends of a stair. A stair is a floor like the others whose height goes
  by the place, sloping for a flight and winding for a spiral. A floor is a rectangle, part of a ring or a
  polygon, and `Rise::kAlong` slopes it in a direction through evenly spaced heights. A `HeightField`
  gives it a surface on a grid, as a floating island has.
- A step in a castle goes in parts of at most 25 cm (`Walk` in `server/world/walking.cc`), which keeps a
  runner from stepping over a wall or past a floor's edge.
- Within 4 m of a site (`kRounded`) a player's place is rounded to a whole centimeter after each tick on
  both sides (`RoundOff`), since places are sent in centimeters. The client's prediction then starts from
  the server's place and ends up in the same one, storey included. The 4 m take a rider over half
  a second, in which the client hears of a rounded place before a stair or a rail comes up. `World::Go` turns a
  player by the way they moved and leaves out a move within one centimeter, since the rounding would
  otherwise turn a player who has just come through a gate beside a site.
- `World::Reaches` asks `WorldGround::Meets` for blows, skills, monsters' sight, talk, trades, picking up and
  duels. Two places meet on one storey or within 2.5 m in height, with no wall and no floor between them at
  the height of a chest. A swing on the first floor stops at the ceiling of the ground floor.
- `Route` (`common/terrain/paths.h`) finds a way over the ground in squares of 1 m and through a castle in
  squares of half a meter (`common/terrain/storey_paths.h`), whose neighbors on another storey are those
  a step leads to. A structure with several ways in from the ground is also a crossing, whose ways from one
  to another are worked out once and join the search over the ground. A monster that hunts within 40 m of
  a structure takes the same way, which leads it up a stair after a player.
- A [mount with wings](pets-and-mounts.md#flying) lands on the courts, the ramparts and the towers with battlements. It
  passes over the roofs, whose slope a body slides down (`Cover::Down`), and under the arches of the bridge.
- NPCs and monsters have a `storey` in their spawns, and a monster goes home to the storey it came from.
- The storey isn't saved. A player who comes back stands on the ground at their x and z where it's open,
  or on the lowest floor there that is (`Terrain::Standing`).

A unit's storey is sent with the place ([Only what's changed](networking.md#only-whats-changed)).

## Drawing

`ModelOf` (`client/scenery/castle/model.h`) builds the meshes in parts when the land loads. Wings,
towers, walls, cloisters, the bridge and the courts are each a part that's seen from afar, with a
second mesh of fine work, such as corbels, tracery and quoins, that's drawn from nearby. The cellar is
groined in stone from the heads of the pillars, a bay to each (`AddVault`). The rooms of
each floor are separate parts, drawn from 26 m, or from 48 m where a door leads outside. Further
off, a dark pane stands in each doorway in their place.

- Openings are cut into the faces of the walls (`AddFace` in `client/scenery/castle/masonry.h`), with
  moldings swept along their arches, tracery and leaded glass in them.
- The inside walls of the rooms, the stairs and [the lobby](factions.md#campus-martius) are courses of beveled
  stones on a bed of mortar (`AddStones` in `client/scenery/castle/stones.cc`), in the colors of the castle's
  `look`. A stone that meets a door, a window or a gable is cut along the outline. The outer walls are smooth
  faces, whose blocks the shader paints.
- `stained.glsl` draws the stained glass as pieces of color with lead between them. The color of a pane's corners
  holds the width, the height and the design (`Glazed` in `client/scenery/castle/openings.cc`). Far off, where a
  pixel covers a piece, a window has the mean color of the design.

  | Window | Design |
  |---|---|
  | Wider than 2.2 m | A flame over a crescent on the lake, the castle above the lake or a rose tree, below the rays of a sky |
  | Up to 2.2 m | Rounds with a flower, a flame or a star on a trellis, in a column for each light |
  | With a stone cross | Clear glass in a colored border, with an emblem in the two upper lights |
  | Rose window | Petals round a hub, by the spokes of the tracery |

  ![Windows of the great hall with a flame on a lake and a rose tree in stained glass](screens/castle-glass.webp)

- Roofs, towers, statues and gargoyles are lathed, lofted and swept from outlines in code. A gargoyle
  (`client/scenery/castle/gargoyle.cc`) crouches at the eaves of the towers and pours out rain while the
  ground is wet (`Weather::DrawSpouts`).
- A statue (`client/scenery/castle/statue.cc`) is a keeper of the castle in a long gown, with a sword or a lit
  candle in the hands by the seed of the fitting. The hood is hollow, with a lining of the same stone that gets
  darker toward the back. Statues in the rooms are 2.7 m high and have 5/8 of the corners round their folds.

  ![A player before a statue in the great court, whose hood is empty and whose hands rest on a sword](screens/castle-statue.webp)

- A fireplace (`client/scenery/castle/hearth.cc`) has an arch between two columns, a mantel and a chimney breast
  with the arms of the castle, in shares of the `width`, `depth` and `height` of the fitting. One
  [fire](buildings.md#fire) burns on the logs. The two in the great hall are 6.4 m wide and 7 m high.

  ![A player before a fireplace of the great hall, with one tall fire under the arch](screens/castle-hearth.webp)

- The courts and the bridge are paved in the cobbles of [a town's streets](buildings.md#streets), since
  `LayCobbles` lays them on what a `CobbleBed` describes (`client/scenery/paving.h`). A bed gives it the height
  of the ground, the places to leave out, such as lawns and walls, and the color and moss of a stone.
  `AddCobbles` (`client/scenery/castle/cobbles.h`) turns the stones into parts of the castle that are drawn
  within 95 m, with flagstones in their place further off. They cast no shadows.

  ![The great court of Candlemere, paved in cobbles, with hooded statues round a fountain and creepers up the columns of the cloister](screens/castle-court.webp)

- Round shafts, such as the pillars of the cellar and the columns of [the lobby](factions.md#campus-martius), are
  courses of beveled stones on a core of mortar (`AddShaft` in `client/scenery/castle/masonry.h`).
- The ivy is the creeper of [a town's wall](buildings.md#the-towns-wall) on the faces of the castle, since
  `GrowCreepers` climbs what a `Trellis` describes (`client/scenery/creepers.h`). `CastleIvy`
  (`client/scenery/castle/ivy.h`) gives it the outer walls, the ramparts, the fronts of the cloisters and the
  towers with their plinths and courses. It leaves out the leaves over doors and windows and those far into an
  open arch. The leaves are 0.25 m long, 28 to a square meter, where a town's are 0.17 m and 60, which keeps the
  ivy of Candlemere under 200,000 triangles.
- The ivy goes into the land's mesh. The castle's lamps are baked into the stones alone, and the ivy takes
  their light from the light map around the camera, as figures do.

  ![Ivy up the columns and round the arches of a cloister in the evening sun, and on the foot of a tower](screens/castle-ivy.webp)

- The trees in the courts are broad-leaved trees of the land, grown by `GrowTree` with the bark, roots and
  crowns of wild ones and drawn in the land's mesh (`CourtTrees` in
  `client/scenery/castle/court_trees.h`), where they give way to the camera as other trees do. Their
  leaves start 4 m up, while a wild tree's start at 10 m. The castle draws the stone ring round a tree,
  whose width is the fitting's `width` and blocks the way.
- The walls of a room keep how much sky and how much torchlight reaches their corners, worked out once as
  the land loads (`Bake` in `client/scenery/castle/rooms.cc`). A torch then costs a pixel two numbers,
  where a point light costs a loop. A stair tower that bulges into a room gets the light of that room on
  the part inside it (`BakeWithin`).
- The stones of courts, gates and forts keep the light of the torches and lanterns beside them in the same
  way (`BakeNight`). It shows while the lamps of the land are lit, and up to three quarters of the moonlight give way to
  it, as on the walls of a town ([Lamplight](buildings.md#lamplight)).
- Tables, benches, shelves, beds, thrones, barrels, pillars and statues shade the light that is worked out this way
  (`client/scenery/castle/shades.h`). `BlockersOf` makes boxes and upright cylinders of them, and `Shadow` has
  those round a light in 64 directions, with the share of the light that passes them. The table has the numbers.

  | Shadow | Value |
  |---|---|
  | Width of a flame, for the soft edge | 0.5 m |
  | Weight of a light in the shadow | The square of the light's share, which gives a place mostly the shadow of the strongest light there |
  | Light left in full shadow | 25%, as if off the walls |
  | Beside a pillar or a plinth | Up to 62% darker, fading over 0.35 m |

- A tile of the floor is 2 m wide, too large for a shadow. `Refined` splits floors, boards and carpets along the
  edges on which the light bends, down to edges of 0.45 m, which adds 8% to the triangles of the rooms. `Spread`
  (`client/render/spread.h`) shares this work out in parts of 256 triangles and the light of the corners in parts of
  1,024. The castle of Candlemere loads in 0.48 s on the M4 Pro with eight threads.
- `Firelight` in `masonry.glsl` turns the torchlight of a corner into a color, which goes from gold beside a flame
  to the red of embers at the end of the reach. It falls off more steeply than light does, because eight torches on
  the two walls of a hall would add up to one even orange. What they leave dark is blue by night and gray by day
  (`styleCold` in `style.glsl`), which keeps the shape of a room visible past the pools of light.
- `InRoom` gives the stones of a room their tone by the same light, from 47% in the dark by day and 72% by night to
  113% close to a torch, since the flat shade of the [art style](art-styles.md#castles-and-crowns) is one for a
  whole room.

  ![A corridor of the castle at night, with a torch over a door, statues that hold candles and a player whose shade falls away from the torch](screens/castle-shadows.webp)

- A figure in a room has a disc of shade at the feet, drawn out by up to 1.1 m away from the torches
  (`Castle::ThrownShade`), since the shadow map has the shadows of the sun alone.
- Figures indoors, with their blades and cloaks, get 42% of the light of the sky, 15% of the sun's and warmth
  from the torches round the player (`Castle::Torchlit`, `LandScene::OnFigures`).
  `Renderer::LightFigures` sets it for the figures of a land before they are drawn. The torches
  shine on them from their sides on top of that, by way of the `GlowMap`
  ([Post-processing](shaders.md#post-processing)).
- The glow map is seen from above and would light one floor by the torches of another. While the player is
  indoors, `Castle::Lights` puts the lights between the floor and the ceiling of their storey in it
  (`StoreyAt`), which for a hall goes up to the roof, and it lets lights further up or down a stair tower
  fade with the height. From outside, the map has the lanterns of the courts and the bridge. The land and the
  walls leave this light out, since it's baked into them, and a spell cast in a room lights the walls.
- The shadow map takes the castle's glass and flames for holes. `castle.vert` folds their triangles away
  while it's drawn (`casting`), since a shader that discards pixels would have to run for all of them.
- Clouds cast their shadows outdoors alone.

The land around it takes the plants, birds and road from the world file as other lands do
([Undergrowth](scenery.md#undergrowth)). `Survey` in `client/scenery/survey.h` marks the top of the crag, the way
in, the wings and the towers as taken, which keeps drifts of heather and lantern posts off the courts,
and counts the lake round the crag as fresh water, for bulrushes and cotton grass to grow along the shore.

`castle.frag` is `world.frag` with `MASONRY` defined, which puts `masonry.glsl` in front of the lighting.
A corner's alpha says what it's made of, and the shader lays courses of blocks, flagstones, slates or
boards out from the corner's texture coordinates, with a color per block, mortar in the joints, moss at the
feet of the walls and wear along the ways people walk. Stones that are in the mesh, such as cobbles, the
inside walls and the courses of a shaft, are of `Stuff::kStone`, which keeps the color of the corner. Joints widen
with the size of a pixel and fade out into the mean of the blocks, which keeps far walls from shimmering.

### What it costs

The counts below are for one frame in Candlemere with a hundred characters round the player at the
highest settings, with the Meadows for comparison. A figure counts as one draw, and shadows and the
mirror in the lake take further draws. The castle takes 11 to 19 ms to lay out and about 780 ms to
build the meshes when the land loads on an M4 Pro. A frame of 2560 by 1440 takes 6 to 8 ms of processor
time to draw there, as in the Meadows, and 8 to 14 ms of the GPU while other programs draw on it too.

| From | Draws | Shadow draws | Mirrored draws | Triangles |
|---|---|---|---|---|
| The Meadows, in the village | 199 | 415 | 35 | 775,000 |
| The gate to Candlemere, with the whole castle in view | 264 | 265 | 73 | 926,000 |
| The bridge | 214 | 121 | 64 | 574,000 |
| The great court | 160 | 129 | 10 | 816,000 |
| The great hall | 192 | 123 | 26 | 703,000 |
| The library | 159 | 136 | 9 | 698,000 |
| The round stair of the great tower | 283 | 132 | 45 | 1,151,000 |

The table is from before the courts had cobbles and most of the ivy. In a view of the great court with a hundred
characters the cobbles add 107,000 triangles and 22 draws and the ivy 75,000 triangles, and the frame takes about
0.4 ms longer. In a view of the gate the ivy adds 52,000 triangles.

The stones of the inside walls add about 300,000 triangles to the rooms, which are drawn from 26 m or 48 m. The
meshes of the castle take about 0.25 s longer to build with them, and the time of a frame in the great hall changed
by less than the noise of the measurement.

## The camera indoors

The camera looks for a clear way from the player's chest to where it wants to be (`Storeys::Clear`), and
comes in at once to 20 cm short of the first wall, floor or roof on it. It goes back out over about a
second once there's room (`FollowCamera::Update` in `client/render/camera.cc`). Where a wall would leave
it less than 4 m, it first rises in steps of 4 degrees up to 58, and takes the lowest one with 4 m or the
one with the most room (`FollowCamera::Indoors`). In the maze of the Crypt, whose corridors are 5 m wide
under a ceiling of 5.4 m, that keeps it 3.4 m or more from a player in the middle of a corridor. With the
player's back to a wall under a low roof it still ends up in their head, and the player is left out of the
picture from 1.1 m. A ceiling fades
out in some games instead, which shows a room from above and hides what makes it one.

## Tests

| Test | What it checks |
|---|---|
| `CastleWorld` (`server/world/castle_test.cc`) | A walk from the land's gate to the top of the great tower and back, walkers in all directions who stay on floors and out of walls, blows and skills that stop at a floor and land beside it, a hunt up a stair, and that a player can walk to each inhabitant |
| `CastleWorld.LeavesAStandingPlayerTurnedWhenTheirPlaceIsRounded` | A place off the grid of centimeters, which the first tick rounds, with the turn of the player before and after |
| `Prediction.GoesUpAndDownACastlesStairsWithTheServer` | The client's place and storey against the server's, equal to the millimeter for 120 walks of five seconds, half of them on stairs, with the server's word four ticks late |
| `Walking.RoundsOffToWholeCentimetersOutOfTheWallsOfAStorey` | A walk into a wall that ends on a centimeter outside of it |
| `Paths.GoUpACastlesStairsFromTheLandAroundItAndDownAgain` | Ways between the land and the floors |
| `Wings` (`server/world/air_test.cc`) | Flights over and around the castle in all directions, one over the lake and under the bridge, and riders dropped over all of it, who end up in the open, in the lake or in a room with a way to the gate |
| `Storeys` (`common/terrain/storeys_test.cc`) | Floors of each shape and slope, turned rails, sites one over the other |
| `Paths.CrossARiverOverADeck`, `Paths.FarFromADeckAreThoseOfTheLandWithoutIt` | A structure on the way, and one that isn't |
| `Budget`, `Parts` | A storey that travels with a place, whole or alone, though worlds are lost |
| `Footing`, `FollowCamera` | Figures without a jump where storeys meet, and a camera on the player's side of walls and ceilings |
| `CastleScenery` | Meshes with doorways that are open and floors where players walk |
| `CastlePrint` | The storey the map shows inside, and the roofs for those in the open |
