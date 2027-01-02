# Grass, plants and islands

This page has what grows and floats in the lands. [The island](island.md) has the ground under it, with the
trees and the rocks.

## Grass

Grass grows on the ground that has the color of grass, as opaque blades that the graphics card places
from their numbers. A biome says how it grows with `turf`, and a land adds `pastures` where it
stands tall, low or not at all ([The world file](world.md#biomes)).

| Part | Where | What it does |
|---|---|---|
| Where it grows | `Meadow`, `client/scenery/meadow.h` | Works out for each square meter of a land how much of it is covered, how much of that is tall and how well it grows, from the land's seed and the world file, as the land loads |
| What presses it down | `Tread`, `client/scenery/tread.h` | Keeps which way the grass is pushed in squares of 0.25 m, 32 m across round the player, and lets it rise again |
| Drawing | `Grass`, `client/scenery/grass.h` with `grass.vert` and `grass.frag` | Picks the tiles in sight, and places, bends and lights their blades |

- It keeps off water, beaches and steep rock through the ground's height and slope, and off trunks,
  boulders, gates, campfires, falls, bridges, roads, furrows, buildings, the town with the wall and the trodden ways in.
  The turf's `shade` thins and lowers it under trees. A texel also holds how far off the wood of the
  nearest trunk or stone wall is, up to 2 m, by which blades keep out of it and stand up to 70% taller beside it.
- The land is cut into tiles of 8 m. A tile holds up to 8,192 blades, whose places, facing and clumps
  come from one texture that all tiles share, turned by quarters from tile to tile. The first blades of
  the texture are spread as evenly as all of them, which lets a far tile draw fewer of them and still
  look even.
- The shader reads the ground's height, normal and color from a texture with a texel per corner of the
  ground, on the same triangle that the ground draws. A blade starts from the ground's color and
  runs to the color of the tip, which varies by patches.
- Past 7.5 to 10 m, by the setting, blades shrink into the ground one by one as others grow wider, and
  their color fades into the ground's. A blade is 5 triangles near the camera, 3 from there and 1 far
  off, and at least about a pixel wide, which keeps it from flickering.
- The light, the clouds' shade, the shadow map, the light map of the fires and windows, the haze and the
  fog are worked out per corner of a blade as `world.frag` does per pixel, from the same textures. The sun shines through blades that stand between it
  and the camera, by the turf's `shine`. Grass casts no shadow, and the water doesn't mirror it.
- The [wind](#wind) bends it as a gust passes. It hardly moves in calm air and lies almost flat in a storm.
- Players, monsters, mounts and pets lean it aside by about a third of the way to the ground, and it rises
  again behind them over about a second. Toward the edge of the map that keeps this, 11.5 to 15.5 m from
  the player, the lean fades out.
  The tread goes to the GPU as a texture, written to four textures in turn. Written to one, the
  upload waited each frame until the GPU had finished the frame that drew with it, which took 23 ms
  of a frame on a busy GPU.

`Renderer::Feet` gives what leans it and by how much. It leans round monsters by their size and 1.5 m round
the player's target. A drop presses it lower within 1 m, a monster's blow blows it half down over the reach of the blow as
it lands, and the ring of a duel's flag lays it flat within 16 m of the player.

The Grass setting has Off, Low, Medium and High.

| Setting | Share of the blades | Thins out from | Ends at |
|---|---|---|---|
| Low, the default on phones and in the browser | 40% | 7.5 m | 40 m |
| Medium | 70% | 9 m | 58 m |
| High, the default on computers | 100% | 10 m | 78 m |

## Wind

The server sends the wind of a land with the [sky](sky.md), in m/s along x and z. `Breeze`
(`client/scenery/breeze.h`) turns it into gusts for all that grows, once a frame for all lands on the screen.
A gust that runs over a meadow goes on into the plants and the crowns of the trees behind it.

```
Sky.wind_x, wind_z
      |
Breeze::Update       wind    the way it blows, and the force from 0 in calm air to 1 in a storm
      |              drift   how far the gusts have run, at 1 m/s + 1.3 times the wind
      |              clock   seconds, for what flutters
gusts.glsl           Gust(at)   0 between the gusts, 1 in one
      |
      +-- grass.vert      a blade bends
      +-- plants.vert     a flower, a fern or a bush bows from the root
      +-- foliage.vert    a crown leans up to 40 cm at the top and swings back, and the leaves flutter
```

- `Gust` is value noise in cells of 18 m, moved by `drift`. Two waves bend the cells, without which the sides of the
  gusts are straight and show the grid.
- The drift is a sum over the frames. Worked out as the time times the wind, a turn of the wind would throw the gusts
  across the land.
- The gusts repeat after 1,152 m, which is where the drift starts again from 0 (`Breeze::kRepeats`). Floats
  stay exact enough that way after days of play.
- Flags, lamps, sails and smoke take the wind of the sky without the gusts.

## Corruption

Corrupted monsters and corrupted ground are black and square, on a strict grid. A face has one of three
dark values, for the top, the side toward the sun and the side away from it, and about half of the cells
are a little lighter than the others. A pale line runs along the upper edges where a step ends.

![Gawain faces a corrupted Woolly Mammoth, whose flank has turned into black squares](screens/corrupted.webp)

- `Cuboid` (`client/render/cells.h`) is a block, and `MeshOf` packs a list of them into a mesh with the
  state of a cell in the attributes that the mesh leaves free. `cells.glsl` places the cells in the
  vertex shader. A patch is one draw call with the life of the patch in the uniforms `grown`, `clock` and `phase`,
  while the cells of figures go through a second `Instances`, where the monsters of a kind that share
  a variant are one instanced call.
- The cells hold still for 5.5 s and change within a sixth of a second, in two steps. In a change about
  one block of 8 × 16 steps in seventeen comes out by a step, while the ones of the change before go back.
  One cell in 170 comes out alone.
- The lines are measured in pixels with `fwidth`, which keeps them 1.3 pixels wide at each distance.
  They fade out on faces between 20 and 8 pixels across.
- `Infest` (`client/figures/corruption.h`) covers a skinned body. It starts from one place on one side,
  which is the head, a shoulder or a leg, and takes an eighth to a third of the surface. The triangles of
  the skin are cut along a grid in the bind pose, whose pitch is about an eighteenth of the size of the
  body, and the pieces in the region lie just over the skin with a rim where they end (`SkinOver`). They
  keep the weights of the skin, which lets them bend with it, while the outline follows the grid. One
  square in six that is flat enough has a block on it, on the bone that most of the surface under it
  follows. A kind has three variants, which the id of the monster picks. Spiders have no skin, and
  `PartCells` covers the parts of their bodies and legs.
- `Overrun` (`client/scenery/blight.h`) covers a patch of ground without gaps, in cells of 100, 50 and
  25 cm with level tops in steps of 12.5 cm. Some of the largest stand up to the knee or the hip where
  the patch is oldest, while a patch with a radius under 2.5 m is one low slab. The outline is the one
  that hurts ([Corrupted ground](gameplay.md#corrupted-ground)), to the squares of 25 cm that it is
  drawn in.
- The grass is gone under a patch and cut short up to 75 cm beside it (`GrassLeft`). A map of 64 × 64 texels
  per patch says how much of it is left and from which growth on, and up to eight of these maps share a
  texture (`cutPlaces` in `grass.vert`). The plants of the undergrowth are left out under a patch. All
  of it is back once the patch has gone.
- Some patches, those with `fog`, have loose cubes of 25 and 12.5 cm over them, in the mesh of the patch.
  They hang up to 2.2 m over the ground and drift up and down by whole steps.
- When a corrupted monster dies, the cells go with the pieces that come off it and crumble in the order
  of their random numbers.

## Undergrowth

![Ferns, lupins and mushrooms between the trees of the Meadows](screens/undergrowth.webp)

What grows, lies and glows between the grass comes from the `plants` of a land's biome
([The world file](world.md#biomes)). It has no collision, and the servers know of the kinds that players
[harvest](crafting.md#harvesting).

| Part | Where | What it does |
|---|---|---|
| What stands in the way | `Survey`, `client/scenery/survey.h` | Maps a land by squares of a meter as it loads, with what trunks, boulders, buildings, the town, gates, fires, falls, bridges, roads and lantern posts take up, and how far off the nearest tree, road and fresh water are |
| Where a kind grows | `Scatter`, `common/content/scatter.h`, with `PlacePlants`, `client/scenery/undergrowth.h` | Rolls dice over the squares of a kind's `spacing` from the land's seed and the kind's name, which gives all machines the same plants |
| What it looks like | `GrowPlant`, `client/scenery/plants.h` | Grows two meshes of a kind from the shape in the world file, each with a plainer one for afar |
| Drawing | `Undergrowth`, `client/scenery/undergrowth.h` with `plants.vert` | Picks the plants in sight and draws those of a mesh together, as instances |

- Drifts come from noise. `Scatter` samples the noise once for the height that leaves the share of the
  land that the world file asks for, and fades the plants out over the edge of a drift.
- `PlacePlants` goes through the squares in stretches of 16 and skips one when the ground there is lower than the
  kind's `lowest` or higher than `highest` (`Scatter::Grows`). That leaves out two thirds of the squares
  in the Meadows, most of them in the sea.
- The plants stand in tiles of 8 m. A frame goes through the tiles in sight and fills one buffer with an
  instance of 44 bytes a plant, up to 16,384 of them. Three buffers take turns, since the graphics
  card may still read the last frame's.
- The plants of a kind share the meshes, and an instance has what differs between them, such as the
  place, the size, the turn and the color. Sharing them is the
  [Flyweight](https://gameprogrammingpatterns.com/flyweight.html) pattern of Game Programming Patterns,
  which the chapter explains with a forest drawn this way.
- Kinds that show from more than 36 m take their plainer mesh from 20 to 24 m away. Plants grow out of
  the ground over the last two fifths of the distance that they show from. Grass and plants measure these
  distances from the camera or from what it follows (`FocusOf` in `client/scenery/chunks.h`), whichever
  is closer, which keeps the ground round the player the same while the camera turns.
- The shader lights a plant per corner from the textures that the grass reads, which hold the clouds'
  shade, the light map, the cover of trees and the damp of the hollows. A plant that glows gives off the plant
  color times `glow`, which the bloom spreads.
- A harvested plant shrinks to the `stub` of the resource in 0.35 s, and grows back in 1.5 s
  (`Undergrowth::set_harvested`). In a land that a player just entered, it has the full size at once.
- A bush is four lumps under leaves of two triangles each, which lie over each other from the top down
  (`AddLeavesOf` in `client/scenery/plants.cc`). `plants.vert` picks the lit or the shaded ink for a leaf by how it
  stands to the light, as `foliage.vert` does for the leaves of a tree, and the leaf darkens toward the foot. A berry
  bush takes about 670 triangles, and gorse 900 with a small blossom on seven leaves in ten. Their plainer meshes have
  two lumps under fewer and larger leaves, in about 90 and 120 triangles.
- Logs and stumps keep one mesh at all distances. A trunk has ten sides and seven rings with random radii,
  tapers to the broken end, and mixes moss into the bark by how far a side faces up.

![A fallen trunk in the Meadows, bent and mossy, with the end broken off](screens/fallen-trunk.webp)

- The 48 plants with a `light`, such as candles, that are nearest to the player within 48 m join the
  lights of the world. The light of the furthest fades as another gets as near.
- Bushes, logs and crystals darken the ground under them with the same marks as boulders.
- Flowers, ferns, reeds and bushes bow to the same [gusts](#wind) as the grass. They lean away from the feet that
  the grass's `Tread` keeps, by about a tenth of their height, and keep their size.
- The Grass setting covers plants too. Medium draws 80% of them from 80% of the distance, Low 50% from
  60%, and Off none.

`GroundPaint` (`client/scenery/ground_paint.h`) works out the ground's color at the corners of the cells
once as the land loads, for the ground's mesh and for the feet of the grass alike. Over the colors that
heights and slopes give, it lays the biome's `floor`, the `blush` of the drifts, the land's roads and the rows of the
plowed fields.

`RoadPath` (`client/scenery/roads.h`) turns a road's places into a step about each meter along a curve
through them, which the survey, the ground, the grass and the lanterns follow. Each
lantern joins the lights of the world at the flame.

## Plowed fields

![A plowed field beyond the lake of the Meadows, with a plow at the line where the furrows end](screens/plowed-field.webp)

A land's `plowed_fields` ([The world file](world.md)) get their plan from `FieldPlan`
(`common/content/plowed_fields.h`), which turns a place into meters right of the middle and past the line. The
terrain, the survey, the grass, the plants and the mesh all ask the same plan.

```
        __            __            crest, up to 18 cm over the ground
      _/  \__       _/  \__
 ____/       \_____/       \____    a furrow between two ridges
```

| Part | Where | What it does |
|---|---|---|
| Earth | `BuildPlowedField`, `client/scenery/furrows.h` | Lays a ridge for each furrow, five strips wide with a cut each half meter, and the clods on them. Clods show up close and cast no shadow |
| Line | the same | Is a level strip 42 cm wide, darker than the furrows. The ridges bend by up to 45 cm on their way and come straight in the last 4 m before it |
| Plow | the same | Stands in the furrow nearest to 13% of the width beside the middle, and leans by 9° |
| Rows | `PlaceRows`, `client/scenery/undergrowth.h` | Sets plants of one size and one direction in exact squares, where the plants of a drift roll dice for all of these |
| Ground | `GroundPaint::AddRows`, `client/scenery/ground_paint.h` | Colors the ground half toward the plants, since the rows end 45 m away and the field shows from further |

- Feet follow the ground below the ridges, since the servers know of the plow alone. The crests are low enough to keep
  boots in sight.
- The Low grass setting leaves out half of the plants of a drift and keeps the rows whole.
- The intro film [The Furrow](cinematics.md) and the quest "The Field beyond the Lake" both use the field of the
  Meadows.

## Leaves on the trees

![Oaks, a birch and firs in the Meadows, with leaves on their crowns](screens/leaves.webp)

A crown is a few lumps of twenty faces in the mesh of the land, which is what the shadow map and the
[land seen from above](#floating-islands) draw. Within 120 m of the camera, `Foliage`
(`client/scenery/foliage.h`) covers those lumps with leaves. A leaf has two or four triangles, and the
graphics card works out where each one goes.

```
GrowTree, AddFir     LeafClump      an ellipsoid of a crown, or a cone for a tier of a fir
      |
Foliage              Instance       64 bytes for a clump, made once as the land loads
      |
Foliage::Gather                     the clumps in sight, with a number of leaves by their distance
      |
foliage.vert                        puts leaf k of the pattern on the clump and turns it in the wind
      |
foliage.frag         FlatLeaf       two tones, a crease and a dark foot, in the inks of the land
```

- All clumps share one pattern of 1,024 leaves on a unit ball, in the order of the R2 sequence of Martin
  Roberts. The first leaves of that sequence are spread as evenly as all of them, which lets a clump far away
  draw the first 40 leaves of the pattern and still be covered all round.
- A clump has 1.5 layers of leaves up close. From 18 m on it has fewer, by the distance to the power of 1.25,
  and they grow by the root of what is missing, which keeps the area that they cover. Leaves shrink away over
  the last fifth of the distance, where the lumps alone carry the crown.
- The clumps are sorted into 12 steps by their number of leaves, once for leaves of two triangles and once for
  the rounder ones of four, which a crown keeps up to 34 times the length of the leaves away, or 20 m on an
  oak. A step is one instanced draw, and a forest takes up to 21 of them.
- A low wave over the surface of a clump pushes leaves out in tufts about a meter across. The same number lights
  them, which leaves the tufts bright and the hollows dark. The lumps under the leaves are darker
  near the camera (`leafed` in `world.frag`), as the inside of a crown is.
- On a fir the pattern runs down the cone of a tier as sprays of needles, longer than they are wide, out to a
  rim that follows the ends of the boughs.
- A leaf that shows the edge turns toward the camera, where it would be a dark line of a pixel. The
  [outlines](art-styles.md#lines) go round single leaves up to 14 m away and thin out by 45 m.
- Leaves flutter with the [wind](#wind) by a few centimeters, and a crown bows to a gust as a whole. Between the
  camera and the player they give way together with the crown ([What gives way to the camera](buildings.md#what-gives-way-to-the-camera)).

| Quality | Leaves up close | Fewer from | Ends at |
|---|---|---|---|
| Low | None | | |
| Medium, the default in browsers and on phones | 55% | 12 m | 60 m |
| High | 100% | 18 m | 120 m |

On an M4 Pro at 1920 by 1080, beside another program on the same graphics card, the fastest of 60 frames took

| View | No leaves | Medium | High | Triangles that High adds |
|---|---|---|---|---|
| The Meadows from the ground | 6.7 ms | 6.6 ms | 7.0 ms | 210,000 on 1.25 million |
| The Meadows from 34 m up | 6.0 ms | 6.2 ms | 6.3 ms | 190,000 on 0.89 million |
| The forest of Candlemere from 8 m up | 7.2 ms | 7.2 ms | 7.8 ms | 700,000 on 1.57 million |
| The forest of Candlemere from the ground | 7.5 ms | 7.4 ms | 8.0 ms | 650,000 on 1.81 million |

The CPU spends about 0.1 ms of a frame on them. The table compares the leaves alone, with everything else of High in
all columns.

### Light through the leaves

![A path through a forest of the Meadows, with spots of sun on the earth and the grass](screens/dapples.webp)

A lump of a crown is closed, and the shadow would be a dark polygon. `land_depth.frag`, which draws the lands into
the [shadow map](shaders.md#post-processing), leaves gaps in the lumps, and the sun or the moon draws spots through them
on the ground and on whoever walks there.

- `LeafGaps` (`client/render/leaf_gaps.h`) draws two layers of value noise, in cells of 51 and 22 cm, into a
  picture of 512 by 512 texels that repeats after 20.48 m. A gap is where the picture is over a limit, which takes
  a sixth of the middle of a crown.
- The picture is read at the place where the ray of light through a leaf crosses a height of 15 m over the sea
  (`crosses`). All leaves on one ray share that place, which puts the gaps of the lumps of a crown, and of crowns
  one behind the other, in line with the light. Most crowns are about that high, which
  lets the spots move over the ground together with the shadow of their crown as the sun goes round.
- Toward the rim the limit falls until the gaps take nine tenths, which leaves a few scattered leaves there in place
  of a straight edge. The rim of a lump is where it turns edge-on to the light, and along the widest ring, where a
  low sun sees the outline. `Triangles::Hem` marks the corners of that ring and of the hem of a fir's tier in two
  spare bits of their normals.
- The gaps drift by up to 6 cm in the [wind](#wind), once back and forth in 6 s.

The gaps cost a read of the picture for each texel of leaves in the map. `nanommo_client_bench` on an M4 Pro at 1920
by 1080 shows no difference from closed lumps. The median of three runs on High is 8.8 ms both in the Meadows and in
Candlemere, and with closed lumps it's 9.0 and 8.8 ms.

## Rock on the hills

Rock takes over from turf 12 m over the sea, or from the biome's `rock_from`, and on slopes of more
than 37° at all heights. `crag.glsl` cuts level rock into blocks and a slope into ledges, and parts both from the
turf by a ragged edge.

![A hillside of the Meadows at night, whose rock lies in ledges with turf on them](screens/crags.webp)

| Step | Where | What it does |
|---|---|---|
| Paint | `GroundPaint`, `client/scenery/ground_paint.h` | Gives a corner of the land two colors, the turf's and the rock's, and the share of rock (`Slope`) |
| Mesh | `AddGround`, `client/scenery/ground.cc` | Puts the rock into the color of the corner, the share into the alpha (186 for turf to 246 for rock) and the turf into the second color of the [rounded normals](art-styles.md#rounded-normals) |
| Edge | `CragAt`, `client/shaders/crag.glsl` | Adds noise to the share, which ends the turf in tongues some meters long |
| Blocks | `CragBlockAt` | Cuts the rock into cells of 3.4 by 2.6 m around random points, seen from above, whose sides go down through all beds |
| Ledges | `CragLedgeAt` | Cuts the blocks by height into beds of 0.8 to 2.3 m, which dip by 6° and slip by up to 1 m from one block to the next |
| Light | `CragFace`, `CragAt` | Darkens the face of a ledge by the way it is turned, puts a light line on the edge and a dark one at the foot |

- A ledge is paint on a smooth slope, which players walk up as before. The face takes up 5% of a slope of 9° and
  about 60% of one of 37°, as the steps of real rock do, and the rest is the top.
- Blocks and beds are cut from the space around the hill and not from the surface, which keeps them in place on a
  slope of any direction and without a seam where it turns.
- On level rock the turf grows along the cracks, up to 25 cm wide near a patch of turf and narrower away from it. On
  a slope it grows at the back of the ledges, and the dark cracks of 1 to 5 cm between two blocks are on the faces.
- Ledges come in between slopes of 9° and 21°. The floor of [Campus Martius](island.md) is level, and has blocks.
- Triangles without rock keep one color a corner and skip the shader's part for it.
- Blades of grass, dust and stones off the ground go by the mix of both colors (`GroundPaint::At`), as they
  did before.

A frame at 1920 by 1080 with rock over half of it takes 0.7 ms longer on an Apple M4 Pro than with the
flat color. `CragBlockAt` looks in four cells, where blocks with a height would take eight, which makes up for the
ledges.

## Boulders

A boulder is a ball with bumps that four to seven planes have cut (`ShapeOfRock` in `common/terrain/rock_shape.h`).
The servers build the same one, since players jump onto it. The client paints it with `BoulderAt` in `crag.glsl`, beside
the rock of the hills.

![Four boulders of the Meadows, the Ashlands and Candlemere, with moss or ash on top, cracks and worn patches](screens/boulders.webp)

| Part | Where it comes from |
|---|---|
| The stone | `color` in the land's `stones`, up to 5% warmer or colder from one rock to the next and from 16% darker to 14% lighter on the plane of a cut |
| The top | Moss, or ash in the Ashlands, in the color `top`. It lies where the stone faces up, in tongues that two noises cut, and `top_share` sets how much of it there is |
| The foot | The color `foot` up to a quarter of the rock's width over the ground, and the ground that climbs it ([below](#where-wood-and-stone-meet-the-ground)) |
| Cracks | The line along which a noise is 0. A second noise opens it up to 2 cm to each side and ends it |
| Worn patches | 10% lighter and 10% darker than the stone, wider than they're high |

- The mesh has the stone's color and the share of moss at the corners, as an alpha of 121 to 184, and the color of the
  moss in the place of the ground's. The shader decides where the moss ends, since a border between two triangles
  would be a saw's edge.
- A boulder is lit by the [rounded normals](art-styles.md#rounded-normals), and takes a line round the outline alone.
- Rocks that stand in the sea or at a bridge have no ground to take a color from, and stay bare.
- `FromAfar` mixes the color of the top into that of the stone for the far land, whose mesh has one color a corner.

Four boulders each in the Meadows and in Candlemere, 5 m from the camera at 1920 by 1080, take 0.1 ms of a frame longer
on an Apple M4 Pro than with one color a triangle.

## Where wood and stone meet the ground

A trunk set on a plain ends in a straight line, and on a slope one side of it hangs in the air. The
client works out where trees and rocks meet their ground as the land loads, into the mesh of the
ground's square, which adds no draw call and no work per frame on the CPU.

| Part | Where | What it does |
|---|---|---|
| The foot of a tree | `RootsOf`, `AddRoots` and `LayDown`, `client/scenery/roots.h` | Grows the roots from the tree's seed and lays them and the foot of the trunk along the terrain |
| The bare ground round it | `Bed`, `client/scenery/roots.h` | Lays a patch of earth and litter over the ground, which reaches out along the roots |
| What the ground is like there | `Soil`, `client/scenery/ground.h` | Gives the color and the normal that the ground's mesh has at a place |
| The blend | `Blend` and `BlendRock`, `client/scenery/roots.h`, with `round.glsl` and `world.frag` | Has the ground climb the bark and the stone unevenly |

- The buried corners of a root go by the lowest ground near them, which keeps the sides in the ground
  where two slopes meet. The backs of the roots follow the ground within 5 cm.
- A corner near the ground carries the ground's color there and the height over the ground, in place of
  the second color of the [rounded normals](art-styles.md#rounded-normals). `PackGrounded` packs the color in 16
  bits and the height in 8, as a number below 0, which tells the two apart.
- `world.frag` compares that height with noise. Where the height is less, the pixel takes the ground's
  color and is lit by the ground's normal, which puts moss, sand, ash or snow on the foot of a trunk by
  the land it stands in. Such a pixel is drawn as the ground is (`kClimbed`).
- The ground climbs at most 70 cm of a trunk of the usual girth and 1.7 m of a giant's, and mostly
  about a third of that. It keeps lower on roots, where the bark shows along the back, and on a rock
  it is a hem of at most 14% of the rock's size.
- Marks are drawn over the ground with their edges broken up by noise, in the land's earth mixed with a
  darker shade of the ground below them.

On an M4 Pro at 1600 by 900 this adds 1 to 5% to the median time of a frame in the woods, or 0.05 to
0.25 ms, and 4 to 11% to the triangles in sight. A land takes 85 to 235 ms longer to load.

### Bark

`bark.glsl` draws the bark of trunks, boughs, roots and logs in the fragment shader, from a place on the
limb that the mesh carries, without a texture. The place comes from `BarkGrain` (`client/scenery/bark.h`) in
the texture coordinates.

| Coordinate | What it holds |
|---|---|
| `x` | The kind of bark times 64, and the grooves counted around the limb from 1 on |
| `y` | Meters along the limb, from the ground for a trunk and from the trunk outward for a root |

- `GroovesOf` gives a limb a whole number of grooves about 16 cm apart, which it keeps from end to end. The
  grooves lie closer together toward the thin end and further apart on the flare of the foot, and they stay
  on the wood as the camera moves.
- `GROOVED` has long cuts that run along the limb, fork, break off and part around knots. `SCALED` has columns
  of ragged plates in uneven rows, `CHARRED` has the same plates without moss and lichen, and `BANDED` has
  dashes across a smooth trunk. A species names one of them
  as the `bark` ([Trees and decorations](world.md#trees-and-decorations)), or a fir is scaled and a
  broad-leaved tree grooved.
- `BarkAt` returns how far a cut covers the pixel, how far the lit edge beside a cut does, and a
  tone for each ridge or plate. The side away from the sun has more and wider cuts, and all of them widen
  toward the foot of the trunk.
- As a pixel grows with distance, the cuts blend into ones twice as far apart and twice as wide, up to 16
  times, before they'd be narrower than about two pixels. A cut under a pixel in width covers a share of it,
  and the last ones fade out where a pixel covers 10 to 25 cm of the trunk. This keeps a trunk from shimmering
  under a moving camera.
- `BarkGrowth` adds moss on the north side of the lowest meters and faint spots of lichen above it.

| Style | What it makes of the bark |
|---|---|
| Woodblock print | Fewer and bolder cuts in the key ink, and an edge of the shade that follows the ridges |
| Original | Darker cuts and ridges that differ in value, under the light of the game |
| Flat color, inked | Cuts in the color of the trunk's shade |
| Painted | Cuts and lit edges in the paint, which the style's light then colors |

Logs and stumps are plants, which `plants.vert` lights at their corners, and `StyledLog` lays the same cuts
over the color that it gives.

A log ends in a cut that leans up to 9° each way, with an edge of bark round the wood. `SawnGrain` gives the
corners their place on the cut, and `Sawn` in `bark.glsl` draws the rings from that.

| Coordinate | What it holds on a cut |
|---|---|
| `x` | 5 times 64, plus 32, plus steps of 2 cm to the right of the heart |
| `y` | Meters up from the heart |

- Rings lie about 3.4 cm apart round a heart beside the middle. They differ in width, run out on part of their way
  and leave room for three cracks that open toward the bark. They fade where a pixel covers 1 to 2.4 cm.
- A plant with a `glow`, such as the charred trunk of the Ashlands, ends in jags. The wood glows between dark rings.

The bark has separate shaders, `bark.vert` and `bark.frag`, which are those of the world with `BARK` defined.
In the common shader it cost 0.5 ms a frame at 1920 by 1028 on an M4 Pro, half of it for passing two more
numbers from the corners of 1.1 million triangles, few of which are wood. `LoadChunks` puts the bark at the
front of the mesh of a chunk, `DrawBark` draws it for the chunks in view, and `DrawWhole` draws the rest.

## Floating islands

`SkyLand` (`client/scenery/sky_land.h`) draws the islands that hang over a land from the shape that
the server and the client share ([Floating islands](island.md#floating-islands)). An island is one
mesh in the world shader, with these parts.

![A floating island, whose stream falls off the edge](screens/islands.webp)

| Part | Built by | How |
|---|---|---|
| Top | `AddSkyTop` | The cells of the ground, with the triangles that cross the edge cut along it, in the colors `Soil` gives the ground of a land |
| Rim | `SkyUnderside` | A lip of turf that hangs over the edge, a layer of earth and a first ledge of rock, in rings of uneven steps |
| Rock below | `SkyUnderside` | Eleven rings from the edge in to the lowest tip, with ribs from noise and ledges that dip to one side. Rings have different numbers of corners and are joined as a zipper, which keeps the faces uneven. The rock is half as bright below an uneven border, from about a third of the way down |
| Crags | `AddCrag` | A leaning, tapered rock with seven sides under each spur |
| Roots and loose rocks | `AddRoot`, `GrowRock` | Roots out of the earth about every 4.5 m along the edge, one in four of them thick and up to 40% as long as the island is deep, and a few boulders that hang beside the island |
| Trees and rocks | `GrowWildTree`, `GrowRock` | The species that grow wild on the land. Their bark is at the front of the mesh and drawn with the shader for bark, as in a chunk ([Bark](#bark)) |

`Terrain::hovering()` marks the ground of the islands, which `Grass` and `Undergrowth` take in place
of a land for a second set of tiles. They keep off the edge and the streams, and follow the grass
setting. An island with a `bob` moves the mesh by a matrix and the grass and plants by an offset per
tile (`lifts` in `grass.vert`). The streams, the figures and drops on it and the camera move along
(`Renderer::LiftAt`).

- The islands are drawn in fog that starts and ends 3.2 times as far away as the land's, which keeps
  their outlines clear from the ground.
- `Falls` draws the water from the spring to the edge as a flat sheet, and the fall as a closed
  body of water ([Shaders](shaders.md)). `SkyWater` cuts the sheet out of a grid of 0.3 m by the distance
  to the pool, the stream and the edge, which joins them in one outline however short the stream is.
- The stream speeds up over the last 4 m and leaves the edge at
  3.2 m/s, which bends it over a radius of 1 m, and falls with drag up to 15 m/s.
- `LipOf` finds where the island ends in front of each column of the stream, and the water bends over
  the edge there.

![A pool on a small island runs over the edge without a break](screens/island-lip.webp)

- A share that grows down the fall (`thinned` in `fall.frag`) opens gaps between the strands. It
  reaches half where a fall lands in the sea, a river or the pool of a brook, where the body spreads
  into foam and splashes. A fall that finds no way for a brook parts into spray and ends at 74% of the
  way down.
- An island drifts by up to 3 m, while the water under it stays where it is. `fall.vert` takes the
  drift back in step with `thinned` (`settling`), which stretches the fall and keeps the foam on the
  water.
- `Sky::CastShade` draws the islands into the green channel of the clouds' picture, as ellipses with
  an uneven outline and a soft edge. The ground, the grass and the plants under the islands multiply
  it with the clouds' shade, which costs the frame one more channel of a read it already does. A test
  walks the sun over the Meadows and checks that the shade stays off the squares of the town.
- An island throws a sharp shadow from the shadow map once the camera looks at a place over the
  lowest point, for the trees on the top. On the ground it stays out of the map.

![The fall of an island spreads into foam where it lands in a river](screens/island-fall.webp)

### Brooks

Where the fall of an island ends over dry ground, it lands in a pool, and a brook runs from there to the nearest
sea, lake or river. The ground under the pool is level, because the terrain digs a `Basin` there
([Basins](island.md#basins)). The client draws the water of both, and bodies walk through it as over dry ground,
which keeps it out of the server. The Meadows have four brooks, 28 to 54 m long.

![The fall of an island lands in a pool with stones around it, which a brook leaves for the river](screens/island-pool.webp)

![A brook from the foot of a fall over a path to the river](screens/brook.webp)

`BrooksOf` (`client/scenery/brooks.cc`) finds the way as the land loads, in about 2 ms.

```
  Terrain::basins()          one under each fall over dry, open ground
        |
        v
  Way::From(place)           Dijkstra over squares of a meter, until 25 cm under the sea
        |                    cost  600 a meter of climb, up to 5 for crossing a slope,
        |                          4 on a road, 400 where trunks, rocks or houses stand
        v
  Rounded, Even, Wind        a step each half a meter, bent to and fro by about a meter
        |
        v
  Brook                      the pool, and a step's middle, the way it runs and both banks
        |
        +--> Falls           the water, in the falls' shader, with mist where the fall lands
        +--> Survey          keeps plants out of the water
        +--> Meadow          thins the grass up to 0.8 m from the banks
        +--> ChunkBuilder    wet earth under it, stones around the pool, and pebbles along the banks
```

The water of the pool is one level sheet, 7 cm over the banks (`Brook::kFull`). The foam runs outward in rings
and thins out before them. The banks of the brook are 0.45 m from
the middle at the pool and 0.8 m after 40 m, with a noise over both. The stones round the pool and the pebbles on the
banks are rocks of the land (`GrowRock`), 0.2 to 1.2 m across, in the colors of the
[`stones`](world.md#fields-of-an-island).

`fall.frag` draws the brooks, the streams on the floating islands and the falls alike
([How water runs](shaders.md#how-water-runs)). On a brook the slope of the ground sets the speed, from 0.8 m/s where
it's level to 5 m/s where it's steep.

### The view from afar

The fog of a clear day in the Meadows starts at 80 m and is full at 360 m, which keeps the colors of the town
and the woods from one side of the land to the other. At night it runs from 60 to 300 m, and in the Ashlands by
day from 60 to 280 m. Mist closes the view at 90 m and rain at 62% of the clear day's distance. What lies past
the end of the fog isn't drawn, and land further than 125 m is drawn from `FarLand`, whose meshes have a quarter
of the triangles.

![Kindlewick at dusk from 150 m away, with a fog that is full at 140 m in the upper picture and at 330 m in the lower one](screens/distance.webp)

A longer view takes more time per frame. Medium and Low quality bring the fog nearer, with the end at
240 and 180 m at most ([Quality](art-styles.md#quality)). These are medians of 90 frames of 1,920 by 1,080
pixels on an Apple M4 Pro, in three runs with another copy of the game open. A frame here includes the copy of the
picture back to the CPU, which the game doesn't make.

| View in the Meadows by day | Fog full at 150 m | At 230 m | At 360 m | At 360 m without `FarLand` |
|---|---|---|---|---|
| From the ground towards the town | 8.2 ms, 144 draw calls | 9.4 ms, 208 | 10.5 ms, 254 | 11.1 ms, 356 |
| From the northern wood | 9.1 ms, 193 draw calls | 10.8 ms, 252 | 11.6 ms, 288 | 12.6 ms, 386 |
| From the northern shore | 8.5 ms, 173 draw calls | 10.3 ms, 250 | 11.3 ms, 302 | 12.8 ms, 402 |

### The view from above

`AloftAt` (`client/scenery/far_land.h`) turns the height of the camera over the ground into a share
from 0 at 14 m to 1 at 55 m, and the frame changes with it. A hill counts as ground up to 10 m, which
keeps the fog steady for a camera that flies over the land.

| What | From above |
|---|---|
| Fog | Starts up to 2.7 times and ends up to 5 times as far away, and the haze thins to a quarter (`AirAloft`) |
| Land further than 125 m | `FarLand`, one mesh for a square of 64 m, with the ground, the leaves on plain trunks, the bare trees and the boulders. Faces share their corners, those that look down are left out, and the ground is darker under the trees, which the shadow map is too short for |
| Chunks with buildings, a wall or a landmark | Drawn as they are, at all distances |
| Sea | A ring of flat water around the grid of waves, out to 8,960 m, which is about a degree under the horizon from the highest flight. Haze by the distance takes the sea into the sky there (`above` in `sea.frag`), and the far clip plane moves from 4 to 13 km. `sea.frag` paints the shoals paler and the deep darker, in uneven bands by the depth, and lays long strokes of light along the waves that come and go, with more of them on the way to the sun |
| Low clouds | `LowClouds`, nine flat cumulus between 26 and 40 m up ([One kind of cloud](sky.md#one-kind-of-cloud)). They drift 14 m back and forth more than 150 m from the middle of the land, which keeps the view of the town clear, and shrink around the camera as it passes their height |
| Outlines | Reach up to 3 times as far |
| Reflections | Off above a share of 0.5, since the waves hide them from there |
| Near plane | Moves from 5 to 25 cm, which gives the depth buffer five times finer steps far away |

A land without floating islands keeps the frame it had, as `FarLand`, `LowClouds` and the ring of
water are built for one that has them. A land that is drawn beside one with islands ([Lands](frame.md#lands))
gets the `FarLand` and the ring too, which `Renderer::Build` does with `aloft`. Figures, grass and plants
end where their settings end them, which is far above the land for a camera on an island.

## Flocks

`Flocks` (`client/scenery/flocks.h`) moves the biome's `flyers` on the client, without the servers, and
two players side by side see different birds. Those with a `startle` sit on open ground, more often near a road, and hop now and
then. A player that comes that near sends the flock up within half a second, and it circles until 9
seconds have passed without a player there. The others stay on the wing over their home, where
butterflies wander from flower to flower. A flyer steers with a limited turn of speed toward a place
on the circle, beats the wings harder uphill and glides in between. Flyers of the day shrink away as it
gets dark.

A flock moves within 90 m of the camera, and a flyer draws within 150 times the span, between 26 and
120 m. They share one mesh of 9,000 corners at most, which the client rewrites once a frame.

## Landmarks

`BuildLandmark` (`client/scenery/landmarks.h`) builds the `landmarks` of a land into the chunks, where the
sun, the shadow map and the water's reflection treat them as the rest of the land. A lighthouse's
windows and lamp light up at night as the town's windows do, and `DrawBeams` draws the two shafts of
light, which add to what's behind them and turn once in 18 seconds. The basalt columns are the
`BasaltColumns` of `client/scenery/basalt.h`, which the crossings stand on too.
