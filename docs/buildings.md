# Buildings and streets

The towns are built from data by code, a house and a street at a time. [Castles](castles.md) have a page to
themselves.

## Buildings

A town's buildings and stone wall are built in code from the numbers and colours of the town in
`data/world.txtpb` ([Town buildings](world.md#town-buildings)), in the flat-shaded low-poly style of
the trees and the palisade. `client/scenery/shapes.cc` has the pieces they share, such as a block, a
frustum between two outlines of as many corners, a bar between two points and a cone, each turned
by a building's frame, whose x runs across the front, y up and z out of it.

- `PlaceBuildings` stands each building on the ground. The floor is the highest ground under the
  footprint, and the footings reach down past the lowest, so that a house on a slope stands on a
  plinth of stone. A gatehouse at a way in stands on the street where the wall crosses the way.
- Stone comes in courses, a block or a ring's face at a time, each a little lighter or darker by a
  hash of the place, which reads as masonry from near and as one surface from afar.
- Wood has the alpha 254, which gives it the world shader's grain, as the palisade's logs have.
  Windows and arrow slits have the alpha 251 (`kLamplit`), and the shader mixes them towards a warm
  lamp's light as night falls, from the atmosphere's `lamplight`, which `Paint` raises from 0.45 by day
  to 1 at night, and to 0.8 in a storm. The windows of houses are openings with [rooms](#rooms-behind-the-windows) behind
  them. `WindowLights` (`client/scenery/ground_map.h`) finds the panes of each window in a chunk's
  mesh by that alpha and puts one warm point light 0.9 m outside of it, which lights the street in
  front of a house at night.
- A planted fir and a wild one are drawn by `AddFir` (`client/scenery/firs.cc`), a trunk and tiers
  of drooping boughs, and a planted broad-leaved tree by `GrowTree`, as a wild one is.
  `AddDecorations` hangs what a building wears where `AddFir` says the boughs are, or on the highest
  of a building's faces over the middle. A fir's bulbs have the alpha 250 and a star 249, which the
  shader draws in their colour, brighter as `lamplight` rises, and the bulbs twinkle by the
  renderer's `clock`, out of step with one another, from a hash of the last bits of their colours,
  which `AddBulb` nudges from one bulb to the next. At night a fir that wears lights also casts a
  warm light round it (`TreeLights`), which is among the town's [lamplight](#lamplight).
- What stands still goes into the chunk it stands in, with the ground and the trees, which draws it
  in the chunk's one draw call, culls it with the chunk and casts a shadow of it into the shadow map.
  The ground round each building's foot is marked bare earth.
- A windmill's sails, the cloth of the flags and of the watchtowers' pennants, and the hands of a clock
  tower, which tell the land's time of day, move (`Movers`), in a mesh that `Renderer::Animate` fills again each frame. The sails turn at the windmill's
  `turns`, faster in a stronger wind. The cloth is a grid that flies out the way the wind blows,
  easing round over a few seconds, ripples in a wave from the pole to the free end, faster in a
  stronger wind, and hangs down the pole in a calm. The flag of a faction hangs from a bar and swings
  away from the pole. A pennant narrows to the tip, and a flag's end
  is cut into tails. Smoke rises from the chimneys in soft sprites that swell, drift downwind and
  fade (`DrawChimneys`).

### Fountains

`BuildFountain` (`client/scenery/fountain.cc`) builds a town's fountain into the chunk it stands in, with a basin of
coursed blocks, a coping, a tiled bottom with coins on it, a turned stem, scalloped bowls and moss, which grows thickest
where the water runs. The heron's lantern is lit at night with the windows.

- `WaterOf` gives the surfaces (`Pool`) and the sheets of falling water (`Spill`), which `Spills`
  (`client/scenery/spills.h`) draws as one mesh with `spill.frag`.
- A sheet leaves the lip at `kSpillSpeed` in the curve of a falling stream, narrows on the way down and is torn into
  strands. A pool takes rings from where the sheets land, and is clear enough elsewhere to show the tiles and coins in it.
- In a land with inks the water is in two tones of the ink that the sea takes at that hour, with long strokes of bare paper
  that move down with the water and thin arcs that spread over the pools. Lamps and lit windows color the strokes at
  night. The sheets are opaque there and write depth, while a land without inks blends them over what is behind.
- `Spills::Draw` lowers the frame's alpha by how much the water hides, which keeps the outlines off it.

### Clockwork figures

`Automatons` (`client/scenery/automatons.h`) draws the figures of `data/automatons.txtpb` that a town or a castle places
([Automatons](world.md#automatons)), through the same `Instances` calls as the players and monsters.

![A clockwork violinist plays in the square for Elaine and Nimue](screens/automatons.webp)

- `CueAt` turns the time since the program started into an act, a clockwork time that runs at the rate of the act in
  steps, and the weight of the act before while the two blend.
- `Rigging::Pose` poses the players' rig with the moves of the act, the same as for a skill, and turns the joints that spin.
  The hands are held on the bow, the broom or a pawn by the inverse kinematics of the skills' `tracks`.
- A figure is one mesh, in which a piece is rigid on a single joint and what stands still, such as the plinth and the chess
  table, is on bone 0. The matrices are uploaded when the clockwork has moved, which it does up to 70 m from the camera, and
  a figure is drawn up to 140 m away.
- The programs start and repeat by the time since the Unix epoch, which the client passes to `Renderer::set_wall_clock`. All
  clients show the same bow stroke at the same time, as far as their clocks agree.
- `Renderer::playing` tells the sounds which loops play, where and how far into them the figures are.

### The town's wall

`StoneWall` (`client/scenery/stone_wall.cc`) builds a town's wall from the numbers in the town's entry as the land
loads, in pieces of 2 m that go into the chunks they stand in. The collision, the camera's boxes along it
and the maps come from the terrain's outline of the wall alone, which the relief stays within half a meter of.

| Part | Where | What it does |
|---|---|---|
| The line | `WallLine`, `client/scenery/wall_line.h` | Holds the center line of the wall, the normal and the ground under it at steps of 0.1 m, by the distance along the wall, and the runs between the gates |
| The faces | `WallShape`, `client/scenery/wall_line.h` | Gives the edges of the courses, how the wall narrows toward the top, where courses have fallen, and the buttresses |
| The stones | `Mason`, `client/scenery/stone_wall.cc` | Lays the blocks, the boulders at the foot, the slabs and merlons on top, buttresses, spouts and the piers at the gates over a core of mortar |
| The ivy | `GrowCreepers`, `client/scenery/creepers.h` | Covers stretches of the wall with leaves, from the foot up |
| The plants in the joints | `GrowTuft`, `client/scenery/creepers.h` | Grows grass, ferns and flowers in joints and in the holes of fallen blocks |
| The moss | `BlendWall`, `client/scenery/stone_wall.h` | Has the ground climb the foot, as it climbs a trunk, and turn into moss above it |
| The plants along the foot | `PlaceVerges`, `client/scenery/undergrowth.h` | Adds the wall's `verges` to the undergrowth |

- The courses follow the ground along the wall's line, evened out over a few meters, and low courses
  are the tallest. Noise moves an edge of a course up and down along the wall, a thick course is laid as two
  thin ones in places, and joints keep 11 cm from the ones under them.
- A block is an outline of four corners moved at random, with a chipped corner in some, and a front that
  stands up to 6 cm proud of the face or 1 cm behind it, with a bevel round it. The bevels on top are lighter
  than those below, which draws the relief without a texture.
- The leaves of the ivy lie over one another in clumps of about 0.6 m. A clump bulges by up to 15 cm, and
  the leaves in it take the normals of the bulge, which gives the styles one shape to shade in place of each leaf.
- Behind the leaves lies a layer in a darker green, in squares of 0.3 m. Where it ends, dark leaves take the
  place of the squares (`AddFringe`), since a straight edge would look like a sheet on the wall.
- A leaf is two triangles, one for the lobes at the sides and one for the tip.
- A leaf has the alpha 248 (`kCreeping`), which the world shader reads as the surface `kCreeper`. It is lit
  by the sun and shaded by what stands in front of the wall, while the reads of the shadow map start 0.2 m
  off the wall, which leaves out the shadows of the leaves on one another. The print draws it in the
  ink of the foliage, and the styles with lines draw none inside a clump. That ink is about 2.5 times as bright
  as the color of a leaf, and a lamp shows the leaf that much brighter too (`kLampOnIvy` in `flat.glsl`).
- The wind moves the leaves on the wall by about a centimeter and the ends of hanging stems by up to 6 cm.
- The grass grows up to the stones, and stands taller beside them as it does beside a trunk.
- The two faces of the wall lie apart in the mesh of a chunk, in pieces 2 m long that `TakeFaces` splits off. The
  renderer leaves out the pieces that the wall hides from the camera, and in the shadow map those it hides from the
  sun (`BehindWall`). That is 30 to 45% of the triangles of the wall in view.

### Houses

`HouseBuilder` (`client/scenery/houses.cc`) builds a house from the numbers in the house entry with a
`Carpenter` (`client/scenery/carpentry.cc`), which measures in the house's meters and moves each
corner as the house leans, bends and twists with the height. What touches the ground stays on the
footprint, and a test holds the walls to it up to a player's head. The quirks roll from the house's
`seed` with integer hashes, which come out alike on each machine.

The two divide the work as the [Builder](https://www.geeksforgeeks.org/system-design/builder-design-pattern/)
pattern does. `Carpenter` has the steps, such as walls, timbers and windows, which add their faces to
the `BuiltParts`, and `HouseBuilder` is the director that calls them in order, from the footings to the
roof. The lamps and the props of a street are made with the same `Carpenter`
(`client/scenery/street.cc`).

- Each floor over the ground floor stands a few degrees out of line with the one under it and juts out
  on brackets. The walls are panels about a meter across, for the bend to show, under timbers in one of
  six patterns or plaster with quoins. The ground floor is laid in stones with an arch round the door.
- `RoofShape` gives the height of a roof at each place in plan, with the ridge hanging in the middle and
  the eaves sweeping out. `AddRoof` lays courses of tiles over it, `AddDormer` and `AddChimney` cut into
  it, and `AddGables` closes the walls up to the underside.
- Where the town has `snow`, it lies longest under the ridge and slides off the eaves in ragged edges, by
  a noise over each slope. Sills, signs, lamps and carts wear a cap of it, icicles hang from the eaves,
  and `DriftSnow` heaps it on the ground along the walls that face away from the sun.
- `BuiltParts` keeps what a building is made of in three lists. The `solid` ones, such as walls, roofs
  and chimneys, are closed, which a test checks edge by edge, and cast shadows. The `trim`, such as
  the fronts of timbers, shows from afar without casting a shadow. The `fine` ones, such as tiles,
  panes, stones, cobbles and the sides of timbers, are drawn in squares of 16 m within 46 m of the
  camera, or 24 m on a phone and in a browser.
- Two more lists hold the `inside` of the rooms and the `glass` before them, which are drawn in the same
  squares as the `fine` pieces. An outer wall and the inner face of it close together, which the test of the edges
  checks as well.
- `LandScene::DrawChunks` goes through the pieces from the nearest on, with what lies on a wall before the wall,
  which lets the GPU skip what they hide.

### Lamps and signs in the wind

What hangs from a hook is a `Hung` in the `BuiltParts`, with the place of the hook and the way along which it
stays still. That covers the shop signs, the lamps over doors and on the walls of passages, and the lanterns on
arms along the roads, on the bridges and at the fountain. Lamps on posts stand still. A passage has lamps at
both walls (`LightPassage` in `client/scenery/houses.cc`), since the camera follows a player through the middle.

![A lamp on the wall of a gate, swinging in the wind](screens/lamp.webp)

They sway on the GPU, as the strings of lights do. `Triangles::Sway` writes how far the wind moves a corner
into the vertex, which grows with the depth under the hook, by 0.2 m a meter for a lamp and 0.18 m for a sign.
`sway.glsl` scales it by two sines whose phase depends on the place, so that neighbors swing out of step, and
by a strength from 0.35 in still air to 0.95 in a gale (`Renderer::Swing`). The light on the ground stays
where it is, since the land is lit as it loads.

### Rooms behind the windows

Each storey of a house is a room with a floor of boards, plastered walls and beams under the ceiling, and it
holds one or two lamps in the style of the lanterns outside. The attics, the dormers and the bays have a lamp
or a niche behind their windows, and so has the shaft of the clock tower. The seed leaves some of the upper
rooms dark, while the ground floor is always lit, since players walk into it.

![A door that opens for a player at night, the same house from inside with the front wall left out, a shop window with the room behind it, and a room by day](screens/houses.webp)

`RoomShell` (`client/scenery/room_walls.cc`) builds the walls of a room from the same `WallOpening`s that the
outer walls are cut with. A `WallSheet` is the outer or the inner face of a wall with the openings left out,
and the reveals between the two close the wall round a window. The lead and the bars of a window stand in the
opening, with a pane behind them. The upright bars of an arched window end at the arch, and one goes across where
the arch begins.

![A stone house in Kindlewick with an arched window beside the door](screens/arched-window.webp)

| Distance from the camera | Window |
|---|---|
| Up to 16 m | Glass at 30% opacity, with the room behind it |
| 16 to 37 m | The glass grows opaque until it looks as it does from afar |
| From 37 m on | The pane alone, dark by day and glowing at night |

A phone and a browser have about half of these distances, as they have for the `fine` pieces.
`LandScene::DrawGlass` draws the near panes after what's solid, square by square from the far to the near.

The lamps in the rooms burn by day too, at half of their strength at night (`kIndoors` in `world.frag`).
[Lamplight](#lamplight) marks what's indoors with a share of light below 0, which also keeps the low sun, the
wet of the rain and the grit of the ground (`FlatGround` in `flat.glsl`) off the walls and the floor of a room.

### Furniture

All rooms with windows are furnished, on the ground floor and upstairs. The ground floor of a house with a trade is
set by the `sign` in the content, and the seed of the house picks one of several uses (`HomeOf`) for the other rooms.

![Six rooms of Kindlewick in the evening, with the hearth of the inn, walls of books and beds under quilts](screens/furniture.webp)

| `sign` | What stands in the room |
|---|---|
| `TRADE_BOOK` | Shelves of books along three walls, a table with piles of books and an open one, a bench |
| `TRADE_SWORD` | Racks with swords under shields, a counter, a chest |
| `TRADE_POTION` | A hearth with a kettle, shelves of bottles, a counter |
| `TRADE_TANKARD` | A hearth, a bar with mugs between barrels, tables with stools |
| `TRADE_SACK` | Shelves of jars and plates, a counter, barrels and sacks |
| `TRADE_LOAF` | A hearth, shelves and a counter with loaves, sacks of flour |
| `TRADE_FISH` | Counters with fish, barrels |
| `TRADE_BOOT` | Shelves of boots, a table with stools, a chest |
| `TRADE_HAMMER` | A forge, an anvil on a stump, a rack of hammers |

| Home | Storey | What stands in the room |
|---|---|---|
| Cottage | Ground | A hearth, a bed under a quilt, a wardrobe, a table |
| Kitchen | Ground | A hearth with a kettle, a dresser with plates, a table, barrels |
| Parlor | Ground | A hearth, a dresser, a table, a bench with a cushion |
| Garden room | Ground | A hearth, a table, pots of plants on the floor and the shelves |
| Study | Both | Shelves of books, a desk with a chair |
| Weaver | Both | A loom, a spinning wheel, shelves of folded cloth |
| Nursery | Both | A bunk bed, a cradle, a wardrobe |
| Bedroom | Upstairs | A bed, a wardrobe, a desk, a dresser |
| Store | Upstairs | Shelves, barrels, sacks and chests |

`FurnitureOf` and `UpstairsOf` (`common/content/furniture.cc`) have a list of pieces for each use, in the order of
their claim to the floor. A piece names a wall and how far along it stands, which makes one list fit rooms from 4 to
6.6 m wide.

- The lists say near and far in place of left and right, for the side with the door and the one away from it. A
  room is a mirror image of the list when the door is on the other side.
- A piece slides along the wall past what already stands there. One that is still in the way of another
  piece is left out, as it is when it would stand in the door or within 0.9 m of the middle of the room.
- The server and the clients work out the same list for the ground floor. `PlanOf` makes a collider of each piece
  except the rug. Bodies walk around it and stand on it after a jump, while it leaves the view free (`open`). The
  storeys above are seen through their windows alone, by the clients.

The client draws a room in three steps, with the windows in the walls.

| Step | Files in `client/scenery/` | What it adds |
|---|---|---|
| `AddFurniture` | `furniture.cc`, `joinery.cc`, `weaving.cc`, `hearths.cc`, `wares.cc` | The pieces and what lies on them. One that would stand before a window ends under the sill (`HighOf`) |
| `HangOnWall` | `hangings.cc` | Pictures, maps, mirrors, tapestries, pans, herbs, tools or a clock, by the use of the room, where neither a window nor a tall piece takes the wall |
| `HangCurtains` and `HangFromBeam` | `hangings.cc` | Cloth beside the windows, and herbs, onions and hams under a beam |

The boards take the color of the beams, while rugs, quilts, cushions and shields take the color of the door. A hearth
is of the stone of the house. The fire in it is one of the land's `fires`, burns by day and night, and is drawn within 37 m of
the camera (`kHearthsFar`), where the panes stop hiding the room.

### Doors

A door swings into the room on hinges at the edge, up to 88 degrees, when a player comes within 2.6 m of it or
an NPC walks by at that distance, and it closes after they leave. Each client works the angle out from the
figures that it shows (`Swung` in `client/scenery/doors.cc`), which takes no message from the server, and the
doorway is open to walk through on the server at all times. A leaf stops short of a body in the way and gives
way to one that walks into it. The hinge line leans with the wall, and `Turned` moves a place on the door round
it at the same height, which keeps the leaf clear of the frame of a crooked house. The doors of a town are one
mesh, in which the corners of a door are written again while it moves.

An NPC that stands by a door leaves it closed, since the merchants would hold theirs open all day. A monster
beside a door leaves it closed as well, and pushes it open as it walks through after a player.

### Streets

`LayCobbles` (`client/scenery/paving.cc`) lays each lane in rows across the way and each square in rings,
a stone at a time, as high as the terrain says players stand. The ground's mesh sinks under them
(`SunkFor`), a plain bed shows between them and from afar, and grass and plants keep off them. A cobble has a
flat top with sides that slope down to the joint. The courts of [a castle](castles.md#drawing) and the lobbies of
[Campus Martius](factions.md#campus-martius) are laid in the same way. One in seven stands about 2 cm higher and is lighter in
color, and nearly one in five has settled lower and is darker, which makes the relief readable from the height
of the camera. In the Meadows a road goes on from the end of the lane at each of the four ways in.

A lane that ends in the open goes on for 8 m (`Paved::kFrays`), where it narrows to 40% of the width
(`Paved::Frayed`). The bed stops, the ground comes back up over the first third, more and more cobbles are
missing, and the ones left are smaller, mossier and further apart.

### A crossing

`RaiseCrossing` (`client/scenery/crossing.cc`) builds the platform for the gates of a land
([Crossings](world.md#crossings)) once, as the land loads, in the pieces that carry the town's buildings to the
chunks of the land.

- Stones lie in rings round a medallion, a row at a time. `Outside` cuts them where a path or the yard of a gate
  crosses them, into convex pieces, which `Slab` insets for the joints.
- `Growth` puts moss and tufts in the joints, more of them toward the edge.
- A taper is a six-sided stone in six courses, which leans a little and thins to half the width at the top, where an
  iron bowl holds the fire.
- The tapers and the ruin burn with the [fire](#fire) that all lands share. By night each one is a point
  light (`FlameLights`), whose reach comes from the height of the flame.
- `CrossingScene::bulks` has the boxes of the basalt and of the cloth of the banners, which the follow camera stays
  in front of. A player who comes out of the gate of Candlemere has the tall banner 11 m behind them, closer than the
  camera is by default.
- A gate on a crossing is the same set of cubes as elsewhere (`GateCubes`, `client/scenery/gate.cc`).

### The magic of a gate

A knot of strands hangs 2 m over the platform of a gate, in the `magic` of the biome it leads to
([Biomes](world.md#biomes)). `Knots` (`client/scenery/knots.cc`) builds one mesh of about 7,000 triangles for all
gates and draws it once per gate in view. The vertices hold which part they belong to and where on it they lie,
and `knot.vert` works out their places on each frame from three numbers.

| Uniform | Range | Meaning |
|---|---|---|
| `phase` | s | how long the knot has moved, which runs at 0.8 of the clock at rest and at 1.7 near a player |
| `anger` | 0 to 1 | how close the player is, from 11 m down to 2.5 m, eased over about a third of a second |
| `gulp` | 0 to 1 | how far the knot is into swallowing a figure |

| Part | How it moves |
|---|---|
| 10 tongues | Two follow each other round each of five closed loops, tilted at different angles. A stretch of a loop leaves the knot at irregular times and returns |
| 5 whips | Shoot out of the core, come loose at the foot and return. All five reach for a figure that goes in |
| Core | A ball whose spikes change places nine times a second |
| 14 shards | Fly off and shrink |
| 3 bolts | Strike one of the crystals over the pillars for a tenth of a beat, two times out of three, or the paving on a crossing, where a gate has neither (`Knot::struck`) |

`knot.frag` gives them three flat tones, with an edge of ink where a surface turns away from the camera and cracks
of light in the dark core. The tones don't depend on the time of day. Between two poses of a figure the knot keeps
the same shape too when the game holds poses (`Knots::set_rate`).

A player who arrives stands with the gate behind them, where the camera looks through the knot. A knot stays whole
there and shrinks to the size that fits beside the line from the camera to the chest of the player
(`Knots::Fits`), down to nothing where it is on the line. It shrinks close to the camera in the same way, before the
whips reach the lens. A click goes through a knot that stands between the camera and the player.

![A player in front of the gate to the Ashlands, with the ring that the magic opened into before on the left, and the small whole knot of today on the right](screens/gate-magic.webp)

A player on the way through a gate is drawn into the knot over 0.6 s and dissolves on the way
(`Transits::Swallow`), as do others who leave from a gate. `PickKnot` finds the knot under the pointer.

### Towers of Campus Martius

`TowerCubes` (`client/scenery/towers.cc`) builds a [tower](factions.md#towers) from 92 instances of the shapes in
`client/render/cube.h`, 7.3 m high.

```
      ,|     |,        four tips and horns, which hold the magic
     //  /\   \\       crystal
    [__|__|__|__]      rim, 2.9 m across
      \_______/        collar and a hoop in the faction's color
      |__|__|_|        three courses that come off
      |_|__|__|
     [_|__|__|_]       two courses that stay as the stump
   [___|___|____]      two courses of the foot, 3.6 m across
```

- A course is a ring of eight beveled stones (`RingStone`), half a stone round from the one below. Each has a
  shade by the place, and about two in five are warmer or cooler than the rest, as in the walls of a town.
- The horns lean out from the rim and the tips lean back in, to 1 m from the middle.
- Banners with two tails hang on the four sides, and glowing crystals stand on the foot and in the wall between them.

A tower comes apart as it is hurt. `TowerStones` lists the stones with the share of the tower's health at which each
one comes off, and `Limbs` drops them as rigid bodies, as it does the
[pieces of monsters](figures.md#pieces-that-fall-off-monsters).

| Health left | What comes off |
|---|---|
| 75%, 65%, 55% and 45% | A tip |
| 50% and 30% | A crystal at the foot |
| 35% and 25% | A horn |
| 0 | The rest, which is the stones of three courses and the rim, the hoop, the collar, the banners with their rods, and what is left of the claws and crystals |

- At 0 the stones start with the velocity of a tower that tips over at 0.8 rad/s about the foot, away from the
  last blow, and 0.9 m/s outward, which has the top land farthest out.
- The foot and the two courses on it stay as the stump, 1.75 m high, with four broken stones on top. `StumpShapes`
  makes static bodies of the courses, which the stones land on and roll off.
- The stones lie for 20 s (`Limbs::kRubbleLies`) and crumble.
- Dust in the color of the stone rolls out at the foot as the tower gives way and 1.1 s later where the top comes
  down, 3.5 m away (`Fx::Raise`), which is the `PUFFS` art that a hard landing of a player raises.
- `Soundboard::Fall` plays the [collapse](sound.md#collapsing-towers), whose main blow is timed to the top.
- A tower back at full health has all the stones again. One that comes into sight hurt or fallen is drawn
  without the stones it has lost.

![A tower of Concordia that has lost the points of the claws, tips over, breaks into stones and lies beside the stump](screens/tower-falls.webp)

`TowerMagic` (`client/scenery/tower_magic.cc`) works out a list of knots per frame, which `Knots::Draw` draws with
the mesh and shader of the gates.

```
 into the swing   0 ------- 0.45 s ------- hit_ms ------- + 0.3 s
 ball             | grows over the tower | flies at the player | bursts |
```

| Knot | Size, against a gate's | What it follows |
|---|---|---|
| Vortex | 0.85 | Hangs between the claws. The `anger` rises to 0.35 once the tower has lost health and to 1 while it throws, and it shrinks to nothing in half a second as the tower falls |
| Ball | 0.32 | Has a bright core (`hot`), and whips that stream out behind it. It aims at the player until it lands |
| Burst | up to 0.45 | Opens and closes round the player, with petals in the faction's color |

- A vortex and a ball are point lights too (`Knots::LightOf`).
- `Soundboard::Burst` plays the landing at the place of the player, synthesized with `Boom`.

### Bridges

`BuildFootbridges` (`client/scenery/footbridge.cc`) builds the mesh of each of the land's
[bridges](island.md#bridges) from the deck that players walk on, with rolls from a seed that the place
gives. The whole of it goes into the meshes of the chunk that the middle is in.

| Part | How it's made |
|---|---|
| Deck | Planks 17 to 33 cm wide laid across, with gaps of 1 to 6 cm, ends that stick out by 5 to 27 cm, and a slight skew and tilt. Two are newer wood |
| Beams | Two under the planks, hewn, with a thickness that changes along them |
| Rails | Posts about every 1.9 m that lean a little, a handrail that dips between them and lies on their inside, a thinner rail at half the height, and one or two braces in most bays |
| Piles | Round logs, darker and green up to 16 to 26 cm over the water, with a beam across their heads, a cross between the two of a pair and struts up to the beams |
| Ends | Stones along the bank at both sides, and a taller post with a lantern of the town's kind on opposite sides |
| Growth | Moss from the ends of some planks inward, in some seams and on some posts, more of it in damp stretches, of which a bridge has at least two, and ivy up three posts and along the rail beside them, whose leaves sway as those on the town's wall do |

The planks, rails, piles and posts cast shadows and show in the river's mirror. The nails, cracks and moss
are in the fine meshes, which are drawn within reach of the camera. The bridge lanterns light up with
those of the roads (`BridgeLanterns`).

### Fire

`Fires` (`client/scenery/flames.h`) draws the fires of a frame in one call, in the flame style of `strokes.frag`
that the skills use as well, among them the firebird. A `Flame` has a place, a height, the radius of the foot
and a color.

![A campfire on the square at night, with orange tongues that end in red tips](screens/campfire.webp)

| Fire | Height | Radius of the foot |
|---|---|---|
| Campfires (`CampfireFlames`) | 0.95 m, less in the rain | 0.34 m |
| Bowls in the canyons (`FireFlames`) | `fires.flame` of the land, 1.2 m in Campus Martius | 0.36 m |
| Bowls of the tapers on a crossing | 1.05 to 1.3 m | 0.3 m |
| Fireplaces of a castle (`AddFireplace`) | 2.7 m in the great hall, 1.5 to 1.6 m in other rooms | 1.1 m, and 0.5 to 0.6 m |
| Lights of a ruin | 0.4 m | 0, which ends in a point |
| Figures that burn (`AddBlaze`) | 0.34 to 1.5 m on a player | 0.09 to 0.42 m |

- A fire is a strip that turns to the camera. The alpha falls from 1 at the foot to 0.1 at the top, and noise
  that rises at 2.2 m/s eats away more of it where the alpha is low, which parts the top into tongues.
- The heat at a pixel picks one of three flat tones, which are a dark red rim, the color of the fire and a pale
  core.
- The place of a fire sets the seed and the phase, which keeps fires next to each other out of step.
- A fire hides the outlines of what is behind it, and starts to fade halfway into the fog of the land.
- Campfires have smoke (`DrawCampfireSmoke`), which gets thicker and paler as the rain puts them out.

### Lamplight

A town's windows, lanterns and lit tree shine on the walls and the cobbles round them and leave the ground
between them dark. `Lamplight` (`client/scenery/lamplight.cc`) works their light out once as the land loads,
on several threads. It fills a grid of 25 cm cubes with the town's solids, a bit for each in blocks of 64
cubes, which takes 1.2 MB for the town of the Meadows. From each corner of the ground and the buildings it walks
to the lights in reach, and keeps the light that arrives and how shut in from the sky the corner is, as under
eaves and in alleys, in the vertex attribute that holds a tangent in other games.
Stones, panes and the parts of furniture under 12 cm take one light for a face. The Meadows come to 3.4
million such places and 7 million ways to a light, most of them in the furnished rooms.
The lamps in a room light the walls and the door, and `Lamplight::At` leaves them out of the light on the
outer walls, the roofs and the street, which the lights in front of the windows stand for.
`world.frag` adds the lamplight as `lamplight` rises at dusk and darkens the sky's light by the rest, at the
same cost for one lantern as for forty. Up to three quarters of the moonlight gives way to it, since a moon
over a lamp would wash the pool of light out and draw a house's shadow through it.

Figures, grass and puddles get the same lights from the `GlowMap` ([Post-processing](shaders.md#post-processing)) when
soft light is on. The map keeps the share of the light that the land is painted with in the alpha of the
colors, which `world.frag` leaves out where it draws the land. A light for the figures alone has twice
the share there, which grass and plants leave out as well. `Lamplight::SightFrom` walks the grid from each
light on 48 ways round it, and a row of a small texture holds how far it gets before a wall on each, which
stops the light in the map there as well. A town's campfires, which flicker and burn by day too, are in the
map alone, with a separate sight and a reach of 6.5 m where a fire in the wild has 15 m.

The windows glow in colors a little apart, since panes differ from each other, and some rooms are dark.

### The camera in town

`BulksOf` gives the camera a box for each floor of a house, which juts out and leans as the floor does
(`BulksOfHouse` in `client/scenery/houses.h`), and a box for the roof, whose sides lean in up to the ridge.
The clock tower and the other towers have theirs too, and `WallBulks` adds boxes along the wall round the town,
open at the four ways in. `FollowCamera` comes in front of one that stands between it and the player in about 0.3 s.
It also checks the lines of sight that a run and a turn of the view lead to within the next 0.35 s (`kForesees`), as far
as the player can walk that way. It starts to come in, to 2.5 m at most, before the corner of a house gets there. Running
along 3,640 straight lines through Kindlewick at 5 m/s, a box stands between the camera and the chest of the player in
1.0% of the frames. Without the look ahead it was 5.3%, in stretches of about a quarter of a second. A turn counts up
to 60° ahead (`kMostSwing`), which a flick of the mouse outruns.
The line of sight that it checks gets 2 cm wider on both sides per meter from the player (`kSpread`), since the beams
and eaves stick out of the boxes and cover more of the picture close to the lens. The camera waits until the way has
been clear for 0.9 s (`kHolds`), which keeps a row of houses from pumping it in and out, and then takes about 2 s to
go back. Nearer than 5 m (`kHoldsFrom`) the wait shrinks with the distance, down to 0.2 s at 1 m, since the player
fills the picture there. The table has what it does where the player has a wall behind them. Chimneys and dormers have
no box, since the camera would jump in and out as the player walks past them, and they can hide the player for a
moment.

| Room behind the player | The camera |
|---|---|
| 1.6 m or more (`kCornered`) | Comes in front of the wall and stays at the same height |
| Less than that | Looks from higher up, at the first pitch with 1.6 m of room, up to 68° (`kClimbs`) |
| Less than that at 68° too | Climbs the wall to 2.6 m over the chest and stays 25 cm in front of it (`kOffTheWall`). It keeps the same direction, which moves the player toward the lower edge of the picture, and tilts down further once the chest is 14° under the middle (`kUnderTheMiddle`) |
| The same under a roof, as in an archway | Stays at the same height and comes in as close as 1 m (`kPressed`), and up to the chest where the wall is nearer than that. It's back at 1 m about 0.3 seconds after such a wall is gone. The player is left out of the picture from 1.1 m |

A player in a house is looked at from the same distance as one outside, since a camera within a room of 4 m
would show the back of their head. `ClearFor` leaves the boxes of the house out, and `HouseCut`
(`client/render/house_cut.h`) opens the house up like a doll's house.

| Part | Gone while the player is in the room |
|---|---|
| The roof, the storeys above, the chimneys and what hangs on the front | Always |
| The ceiling | When the camera is less than 45 cm under it, or over it |
| One of the four walls | When the camera is 15 cm or more behind it |

A part takes a quarter of a second to go or to come back, in the dots that the world shader thins a crown with. A
player counts as inside from the doorway on, and as outside again 80 cm in front of the wall, which keeps the
house from changing back and forth under someone who stands on the steps. The parts of a house lie one after
another in the mesh of the square it stands in (`Chunk::Stand`), and `LandScene::DrawCut` draws the ones that are left. The shadow map
keeps the house whole, and the room stays in that shade.

The client builds the town again with the land, so that saving `world.txtpb` while the client runs with
`--watch` redraws them, as it does the palisade.

### What gives way to the camera

A camera that follows the player from 4 to 40 m passes through the crowns of the woods. `Parting`
(`client/render/parting.h`) says how much is left of a leaf, a trunk or a wall at a place, and
`parting.glsl` has the same sum for the GPU.

- Near the lens a surface thins out and is gone before the camera reaches it, which keeps the camera from
  showing the inside of a crown. At 15 m from the player, leaves start to thin 4 m from the lens and are gone
  at 1.4 m, trunks and street furniture from 1 m to 0.3 m, and walls from 0.6 m to 0.25 m.
- Between the lens and the chest of the player the leaves lose up to 55% of their dots, in a round part with a
  soft edge that narrows toward the lens and grows with the distance of the camera. Walls stay solid there, since
  the camera moves in front of them. What stands beside the player or behind them stays whole.
- The single leaves in front of a crown shrink to the share that is left there. Those of a fir shrink to the square of that share,
  since they lie in more layers.
- Street furniture loses up to 70% of the dots in the same part. That covers stalls, wells, lamp posts, flags,
  props, fountains with their water, the lanterns along the roads, and the tapers, the ruin and the signposts of a
  crossing. The camera doesn't move in front of these, since it would jump with each post that a player runs past.
- A shop sign is gone in that part and close to the lens, since it hangs at the height of the camera and is 1 m tall.
- A tower of Campus Martius goes by the rule of street furniture until it falls (`PartedTowers` in
  `client/scenery/parted_towers.h`). The vortex shrinks between the lens and the player, as the magic of a gate does,
  while a ball that it throws stays the same size.
- A trunk that hides the player fades as a whole, with the boughs and roots, to a third of the strength
  (`TrunkFades` in `parting.h`). A hole in it that followed the camera would draw more attention than the player.
- The water of a fall, from a hill or a floating island, thins out by the rule of the leaves. A stream on the ground
  stays whole.
- Boughs more than 4 m over the player go by the rule of the trunks at first and by the rule of the leaves
  from 9 m on, so that a crown doesn't leave the branches in the air.

| Left | Leaves | Trunks and boughs | Street furniture | Shop signs | Buildings and the town's wall |
|---|---|---|---|---|---|
| Whole from the lens, at a distance of d meters | 1 + 0.2 d, from 2 to 6 m | 1 m | 1 m | 3.6 m | 0.6 m |
| Gone | 0.35 of that | 0.3 m | 0.3 m | 1.5 m | 0.25 m |
| Half the width of the thinned part at the player | 1 + 0.13 d | | 1 + 0.13 d | 1 + 0.13 d | |
| Half the height | 1.4 + 0.13 d | | 1.4 + 0.13 d | 1.4 + 0.13 d | |
| Dots gone in the middle | 55% | | 70% | 100% | |

`GivesAs` (`client/scenery/buildings.cc`) sorts the buildings of a town into these columns, and a test compares it with
the boxes of `BulksOf`. The moving cloth of the flags is a separate mesh (`Movers`), which `LandScene::DrawMovers`
draws by the rule of the street furniture while one of the `boxes` is in the way, and with the shader of the land
otherwise. `Renderer::SharedPrograms` gives the light of a frame to `parting.frag` in the frames that draw with it.

`TrunkFades::Update` looks once per frame for trunks on the line from the camera to the chest of the player. At most two
fade at once, those nearest to the middle of the body, and the rule depends on whether the player stands. A player in a
fight stays behind a trunk, while one who runs is past most of them before they would have faded.

| The camera and the player | A trunk counts when it hides | And starts to fade after |
|---|---|---|
| Move at less than 1.5 m/s, as in most fights | The middle of the body, which is about half of it | 0.1 s |
| Move faster | 20 cm on both sides of the middle, which leaves out a thinner trunk | 0.5 s |

The fade takes a quarter of a second. The trunk comes back in the same time once the edge is 30 cm away from the middle
of the body.

`LandScene::DrawFaded` blends such a trunk over the finished land, figures and water. `DepthLayer`
(`client/render/depth_layer.h`) first takes the depth of the faded trunks alone, and `parting.frag` then draws the
pixels that match it, which blends the nearest surface of a trunk once, independent of the order of the triangles. The
trunk leaves no depth in the frame, and the outlines that a style finds in the depth belong to what stands behind
it. `LayerEdge` in `parting.glsl` draws the outline of the trunk from the layer, at the same strength as the wood. With a
trunk 4 m in front of the player this and the thinned leaves take 0.4 ms of the GPU on an M4 Pro at 1920 by 1028.

A fall is blended in the same way, since dots in white water look like noise. `Falls::Draw` compares the boxes around
the falls with the thinned part. A fall that reaches it is drawn three times, once into the `DepthLayer`, once for
the water that stays whole, and once for the thinned water, which is blended and leaves no depth. The two parts
overlap from 99% of the full strength on, where the blended one takes the mark of the [outlines](art-styles.md#lines)
off the frame, since the break in the depth would draw a line around the opening. What stands behind the water keeps
the outlines. The mirror in the water draws the falls whole.

![A fall of a floating island drawn whole at the left, and thinned out in front of the player at the right](screens/waterfall-parting.webp)

Leaves, and all wood close to the lens, are drawn in dots a pixel wide and without blending. Which dots go first comes
from the place of the pixel on the screen, by a sequence that spreads them evenly at each share
(`Parted` in `parting.glsl`). They keep still while the camera moves, and what's behind shows through as if
through a veil. Where several leaves lie behind each other, the dots of the nearest one that is left win, which
saves sorting them. The lines of the print would go round each dot, and the dots write the same mark
into the frame as a blade of grass does, which tells it to leave them out.

The dots need a `discard`, which would cost the whole world the sorting described under [Crowds](frame.md#crowds).
`parting.frag` is `bark.frag` with `PARTING` defined, and it draws few triangles. `LoadChunks` notes where the
mesh of a chunk has the trees and buildings, in runs of 48 triangles with a box round each (`Chunk::Stand`). For
each frame `LandScene::Part` picks the runs that reach the lens or the thinned part and those of a trunk that
fades, `DrawWhole` and `DrawBark` leave them out of their chunk, and `DrawParting` draws them after the rest of
the land, where the depth of what is nearer already hides some of them. The shadow map and the mirror in the
water draw the whole chunk, so a tree that dissolves or fades still casts a shadow. On an M4 Pro at 2560 by 1440
this takes from 0 to 0.35 ms of the GPU in the woods and in the lanes, and about 0.6 ms while the lens is in the
middle of a fir, where a part of it goes to the land that the needles hid before.

`Renderer::set_camera` asks for it with the second argument, which the world sets and the login scene and the
cinema don't. The magic over a gate shrinks instead of thinning out ([The magic of a gate](#the-magic-of-a-gate)). A
name shows through leaves that have thinned in front of it (`Sight` in
`client/ui/looks/sight.h`). Plants shrink into the ground within 2.4 m of the lens instead, as grass does within
1.8 m.
