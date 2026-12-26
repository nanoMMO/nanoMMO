# Grass, plants and islands

This page has what grows and floats in the lands. [The island](island.md) has the ground under it, with the
trees and the rocks.

## Grass

Grass grows on the ground that has the color of grass, as opaque blades that the graphics card places
from their numbers. A biome says how it grows with its `turf`, and a land adds `pastures` where it
stands tall, low or not at all ([The world file](world.md#biomes)).

| Part | Where | What it does |
|---|---|---|
| Where it grows | `Meadow`, `client/scenery/meadow.h` | Works out for each square meter of a land how much of it is covered, how much of that is tall and how well it grows, from the land's seed and the world file, as the land loads |
| What presses it down | `Tread`, `client/scenery/tread.h` | Keeps which way the grass is pushed in squares of 0.25 m, 32 m across round the player, and lets it rise again |
| Drawing | `Grass`, `client/scenery/grass.h` with `grass.vert` and `grass.frag` | Picks the tiles in sight, and places, bends and lights their blades |

- It keeps off water, beaches and steep rock through the ground's height and slope, and off trunks,
  boulders, gates, campfires, falls, bridges, roads, buildings, the town with its wall and the trodden ways in.
  The turf's `shade` thins and lowers it under trees. A texel also holds how far off the wood of the
  nearest trunk or stone wall is, up to 2 m, by which blades keep out of it and stand up to 70% taller beside it.
- The land is cut into tiles of 8 m. A tile holds up to 8,192 blades, whose places, facing and clumps
  come from one texture that all tiles share, turned by quarters from tile to tile. The first blades of
  the texture are spread as evenly as all of them, which lets a far tile draw fewer of them and still
  look even.
- The shader reads the ground's height, normal and color from a texture with a texel per corner of the
  ground, on the same triangle that the ground draws. A blade starts from the ground's own color and
  runs to the color of its tip, which varies by patches.
- Past 7.5 to 10 m, by the setting, blades shrink into the ground one by one as others grow wider, and
  their color fades into the ground's. A blade is 5 triangles near the camera, 3 from there and 1 far
  off, and at least about a pixel wide, which keeps it from flickering.
- The light, the clouds' shade, the shadow map, the light map of the fires and windows, the haze and the
  fog are worked out per corner of a blade as `world.frag` does per pixel, from the same textures. The sun shines through blades that stand between it
  and the camera, by the turf's `shine`. Grass casts no shadow, and the water doesn't mirror it.
- The weather's wind bends it, in gusts that roll across the land along the wind. It hardly moves in
  calm air and lies almost flat in a storm. The gusts move by a distance that adds up from frame to
  frame, since a turn of the wind would otherwise throw them across the land.
- Players, monsters, mounts and pets lean it aside by about a third of the way to the ground, and it rises
  again behind them over about a second. Toward the edge of the map that keeps this, 11.5 to 15.5 m from
  the player, the lean fades out.
  The tread goes to the GPU as a texture, written to four textures in turn. Written to one, the
  upload waited each frame until the GPU had finished the frame that drew with it, which took 23 ms
  of a frame on a busy GPU.

`Renderer::Feet` gives what leans it and by how much. It leans round monsters by their size and 1.5 m round
the player's target. A drop presses it lower within 1 m, a monster's blow blows it half down over its reach as
it lands, and the ring of a duel's flag lays it flat within 16 m of the player.

The Grass setting has Off, Low, Medium and High.

| Setting | Share of the blades | Thins out from | Ends at |
|---|---|---|---|
| Low, the default on phones and in the browser | 40% | 7.5 m | 40 m |
| Medium | 70% | 9 m | 58 m |
| High, the default on computers | 100% | 10 m | 78 m |

## Corruption

Corrupted monsters and corrupted ground are covered in cells, which are square, near black and set on a
strict grid. The print leaves the cells as they are. A face has one of three dark values, for
the top, the side toward the sun and the side away from it, and the larger faces have an ink line
round them. Some of the cells that stand out have a hairline of one cold color along an edge.

![Gawain faces a corrupted Woolly Mammoth, whose body comes apart into black squares](screens/corrupted.webp)

- `Cuboid` (`client/render/cells.h`) is a cell, and `MeshOf` packs a list of them into a mesh with the
  state of a cell in the attributes that the mesh leaves free. `cells.glsl` places the cells in the
  vertex shader. A patch is one draw call with its life in the uniforms `grown`, `clock` and `phase`,
  while the cells of figures go through a second `Instances`, where the monsters of a kind that share
  a variant are one instanced call.
- Four kinds of cell share the grid. A black one is the usual, a cut one keeps the color of the surface
  that it lifts, a bare one is the paper of the print, and a frame is the outline alone.
- The cells hold still for 5.5 s and change within a sixth of a second, in two steps. In a change about
  one row in fourteen sinks by a pitch, while the rows of the change before come back up, and one cell
  in 170 slides out.
- The hairlines are measured in pixels with `fwidth`, which keeps them 1.6 pixels wide at each
  distance, and faces under 7 pixels across are drawn without them.
- `Infest` (`client/figures/corruption.h`) covers a skinned body. It lays a grid over the bind pose with
  a pitch of about a fiftieth of the size of the body, and puts cells of one, two and four pitches where
  the surface passes through, with the larger ones on the flat parts, where they don't stick out. They
  start from one place on one side, which is the head, a shoulder or a leg, and thin out from there over
  an eighth to a third of the surface. A bone thinner than five pitches gets bands two pitches wide that
  are as wide as the limb, and the cells on an antler are as wide as its branch. A cell follows the bone
  that most of the surface under it follows. A kind has three variants, which the id of the monster
  picks. Spiders have no skin, and `PartCells` covers the parts of their bodies and legs.
- `Overrun` (`client/scenery/blight.h`) covers a patch of ground, in cells of 100, 50 and 25 cm that
  follow the terrain. Their heights come in steps of 5 cm, and groups a meter wide stand higher where
  the patch is oldest, up to the knee or the hip. The outline is the one that hurts
  ([Corrupted ground](gameplay.md#corrupted-ground)), apart from a few single cells that lie loose in
  the grass round it.
- The grass under a patch is cut to the height of the ground, by two maps of 64 × 64 texels that say
  where a patch has grown over it (`cutPlaces` in `grass.vert`), and the plants of the undergrowth are
  left out. Both are back once the patch has gone.
- The fog over a patch is 15 upright slats that turn to the camera (`FogOver`, `slats.vert`), blended
  without depth writes. Their ends break up into squares of 12.5 cm and they shift along the grid by a
  quarter of a meter at a time.
- When a corrupted monster dies, its cells go with the pieces that come off it and crumble in the order
  of their random numbers.

## Undergrowth

![Ferns, lupins and mushrooms between the trees of the Meadows](screens/undergrowth.webp)

What grows, lies and glows between the grass comes from the `plants` of a land's biome
([The world file](world.md#biomes)), and the client alone knows of it. It has no collision.

| Part | Where | What it does |
|---|---|---|
| What stands in the way | `Survey`, `client/scenery/survey.h` | Maps a land by squares of a meter as it loads, with what trunks, boulders, buildings, the town, gates, fires, falls, bridges, roads and lantern posts take up, and how far off the nearest tree, road and fresh water are |
| Where a kind grows | `Habitat` and `PlacePlants`, `client/scenery/undergrowth.h` | Rolls dice over the squares of a kind's `spacing` from the land's seed and the kind's name, which gives all machines the same plants |
| What it looks like | `GrowPlant`, `client/scenery/plants.h` | Grows two meshes of a kind from its shape in the world file, each with a plainer one for afar |
| Drawing | `Undergrowth`, `client/scenery/undergrowth.h` with `plants.vert` | Picks the plants in sight and draws those of a mesh together, as instances |

- Drifts come from noise. `Habitat` samples the noise once for the height that leaves the share of the
  land that the world file asks for, and fades the plants out over the edge of a drift.
- The plants stand in tiles of 8 m. A frame goes through the tiles in sight and fills one buffer with an
  instance of 44 bytes a plant, up to 16,384 of them. Three buffers take turns, since the graphics
  card may still read the last frame's.
- The plants of a kind share its meshes, and an instance has what differs between them, such as the
  place, the size, the turn and the color. Sharing them is the
  [Flyweight](https://gameprogrammingpatterns.com/flyweight.html) pattern of Game Programming Patterns,
  which the chapter explains with a forest drawn this way.
- Kinds that show from more than 36 m take their plainer mesh from 20 to 24 m away. Plants grow out of
  the ground over the last two fifths of the distance that they show from. Grass and plants measure these
  distances from the camera or from what it follows (`FocusOf` in `client/scenery/chunks.h`), whichever
  is closer, which keeps the ground round the player the same while the camera turns.
- The shader lights a plant per corner from the textures that the grass reads, which hold the clouds'
  shade, the light map, the cover of trees and the damp of the hollows. A plant that glows gives off its
  color times its `glow`, which the bloom spreads.
- Logs and stumps keep one mesh at all distances. A trunk has ten sides and seven rings with random radii,
  tapers to its broken end, and mixes moss into its bark by how far a side faces up.

![A fallen trunk in the Meadows, bent and mossy, with its end broken off](screens/fallen-trunk.webp)

- The 48 plants with a `light`, such as candles, that are nearest to the player within 48 m join the
  lights of the world. The light of the furthest fades as another gets as near.
- Bushes, logs and crystals darken the ground under them with the same marks as boulders.
- Flowers, ferns, reeds and bushes sway in the same gusts as the grass. They lean away from the feet that
  the grass's `Tread` keeps, by about a tenth of their height, and keep their size.
- The Grass setting covers plants too. Medium draws 80% of them from 80% of the distance, Low 50% from
  60%, and Off none.

`GroundPaint` (`client/scenery/ground_paint.h`) works out the ground's color at the corners of its cells
once as the land loads, for the ground's mesh and for the feet of the grass alike. Over the colors that
heights and slopes give, it lays the biome's `floor`, the `blush` of the drifts and the land's roads.

`RoadPath` (`client/scenery/roads.h`) turns a road's places into a step about each meter along a curve
through them, which the survey, the ground, the grass and the lanterns follow. Each
lantern joins the lights of the world at its flame.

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

- The buried corners of a root go by the lowest ground near them, which keeps its sides in the ground
  where two slopes meet. The backs of the roots follow the ground within 5 cm.
- A corner near the ground carries the ground's color there and its height over the ground, in place of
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
  as its `bark` ([Trees and decorations](world.md#trees-and-decorations)), or a fir is scaled and a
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

The bark has separate shaders, `bark.vert` and `bark.frag`, which are those of the world with `BARK` defined.
In the common shader it cost 0.5 ms a frame at 1920 by 1028 on an M4 Pro, half of it for passing two more
numbers from the corners of 1.1 million triangles, few of which are wood. `LoadChunks` puts the bark at the
front of the mesh of a chunk, `DrawBark` draws it for the chunks in view, and `DrawWhole` draws the rest.

## Floating islands

`SkyLand` (`client/scenery/sky_land.h`) draws the islands that hang over a land from the shape that
the server and the client share ([Floating islands](island.md#floating-islands)). An island is one
mesh in the world shader, with these parts.

![A floating island, whose stream falls off its edge](screens/islands.webp)

| Part | Built by | How |
|---|---|---|
| Top | `AddSkyTop` | The cells of the ground, with the triangles that cross the edge cut along it, in the colors `Soil` gives the ground of a land |
| Rim | `SkyUnderside` | A lip of turf that hangs over the edge, a layer of earth and a first ledge of rock, in rings of uneven steps |
| Rock below | `SkyUnderside` | Eleven rings from the edge in to the lowest tip, with ribs from noise and ledges that dip to one side. Rings have different numbers of corners and are joined as a zipper, which keeps the faces uneven. The rock is half as bright below an uneven border, from about a third of the way down |
| Crags | `AddCrag` | A leaning, tapered rock with seven sides under each spur |
| Roots and loose rocks | `AddRoot`, `GrowRock` | Roots out of the earth about every 4.5 m along the edge, one in four of them thick and up to 40% as long as the island is deep, and a few boulders that hang beside the island |
| Trees and rocks | `AddWildTree`, `GrowRock` | The species that grow wild on the land. Their bark is at the front of the mesh and drawn with the shader for bark, as in a chunk ([Bark](#bark)) |

`Terrain::hovering()` marks the ground of the islands, which `Grass` and `Undergrowth` take in place
of a land for a second set of tiles. They keep off the edge and the streams, and follow the grass
setting. An island with a `bob` moves its mesh by a matrix and its grass and plants by an offset per
tile (`lifts` in `grass.vert`). Its streams, the figures and drops on it and the camera move along
(`Renderer::LiftAt`).

- The islands are drawn in fog that starts and ends 3.2 times as far away as the land's, which keeps
  their outlines clear from the ground.
- `Falls` draws a stream from the pool at the spring to the edge as a sheet, and its fall as a closed
  body of water ([Shaders](shaders.md)). The stream speeds up over its last 4 m and leaves the edge at
  3.2 m/s, which bends it over a radius of 1 m, and falls with drag up to 15 m/s.
- A share that grows down the fall (`thinned` in `fall.frag`) cuts it into strands and those into
  drops. It reaches half where a fall lands in the sea or a river, where the body spreads into foam and
  splashes, and one at 74% of the way down over dry ground, where the fall is gone. A brook starts
  under it.
- An island drifts by up to 3 m, while the water under it stays where it is. `fall.vert` takes the
  drift back in step with `thinned` (`settling`), which stretches the fall and keeps its foam on the
  water. `fall.frag` cuts shorter strokes far down, where the water is fast.
- `Sky::CastShade` draws the islands into the green channel of the clouds' picture, as ellipses with
  an uneven outline and a soft edge. The ground, the grass and the plants under the islands multiply
  it with the clouds' shade, which costs the frame one more channel of a read it already does. A test
  walks the sun over the Meadows and checks that the shade stays off the squares of the town.
- An island throws a sharp shadow from the shadow map once the camera looks at a place over its
  lowest point, for its trees on its own top. On the ground it stays out of the map.

![The fall of an island spreads into foam where it lands in a river](screens/island-fall.webp)

### Brooks

Where the fall of an island ends over dry ground, a brook runs from there to the nearest sea, lake or river.
The client draws it over the ground as it is, and bodies walk through it as over dry ground, which keeps it out
of the server. In the Meadows there are four, 31 to 53 m long.

![A brook from the foot of a fall round a hill to the river](screens/brook.webp)

`BrooksOf` (`client/scenery/brooks.cc`) finds the way as the land loads, in about 2 ms.

```
  LandingOf(stream)          the place under the fall, nullopt over water
        |
        v
  Way::From(place)           Dijkstra over squares of a meter, until 25 cm under the sea
        |                    cost  600 a meter of climb, up to 5 for crossing a slope,
        |                          4 on a road, 400 where trunks, rocks or houses stand
        v
  Rounded, Even, Wind        a step each half a meter, bent to and fro by about a meter
        |
        v
  Brook::steps               the middle, the way it runs, and both banks
        |
        +--> Falls           the water, in the falls' shader, with mist where the fall lands
        +--> Survey          keeps plants out of the water
        +--> Meadow          thins the grass up to 0.8 m from the banks
        +--> ChunkBuilder    wet earth under it, and pebbles along the banks
```

The banks are 0.3 m from the middle at the spring and 0.7 m after 40 m, with a noise over both. The brook in
the west skirts a hollow, whose edge is up to 0.3 m higher than the ground before it.

`Level` in `fall.frag` draws water that runs level with the inks that `sea.frag` gives the river (`PrintBands`
in `print.glsl`), the deep color along its middle, a line of foam at the banks, ripples that move with the
stream, and the shadows of the trees. Where the ground gets steep, which `fallen` measures, and where a fall
lands, the water turns to the foam of the falls. The streams on the floating islands are drawn the same way.

### The view from above

The fog hides a land from 90 to 170 m on, since the ground has too much detail to draw it whole.
`AloftAt` (`client/scenery/far_land.h`) turns the height of the camera over the ground into a share
from 0 at 14 m to 1 at 55 m, and the frame changes with it. A hill counts as ground up to 10 m, which
keeps the fog steady for a camera that flies over the land.

| What | From above |
|---|---|
| Fog | Starts up to 2.7 times and ends up to 5 times as far away, and the haze thins to a quarter (`AirAloft`) |
| Land further than 125 m | `FarLand`, one mesh for a square of 64 m, with the ground, the leaves on plain trunks, the bare trees and the boulders. Faces share their corners, those that look down are left out, and the ground is darker under the trees, which the shadow map is too short for |
| Chunks with buildings, a wall or a landmark | Drawn as they are, at all distances |
| Sea | A ring of flat water around the grid of waves, out to 8,960 m, which is about a degree under the horizon from the highest flight. Haze by the distance takes the sea into the sky there (`above` in `sea.frag`), and the far clip plane moves from 4 to 13 km. `sea.frag` paints the shoals paler and the deep darker, in uneven bands by the depth, and lays long strokes of light along the waves that come and go, with more of them on the way to the sun |
| Low clouds | `LowClouds`, nine rows of domes with flat feet between 26 and 40 m up. They drift 14 m back and forth more than 150 m from the middle of the land, which keeps the view of the town clear, and shrink around the camera as it passes their height |
| Outlines | Reach up to 3 times as far |
| Reflections | Off above a share of 0.5, since the waves hide them from there |
| Near plane | Moves from 5 to 25 cm, which gives the depth buffer five times finer steps far away |

A land without floating islands keeps the frame it had, as `FarLand`, `LowClouds` and the ring of
water are built for one that has them. A land that is drawn beside one with islands ([Lands](frame.md#lands))
gets the `FarLand` and the ring too, which `Renderer::Build` does with its `aloft`. Figures, grass and plants
end where their settings end them, which is far above the land for a camera on an island.

## Flocks

`Flocks` (`client/scenery/flocks.h`) moves the biome's `flyers` on the client, without the servers, and
two players side by side see different birds. Those with a `startle` sit on open ground, more often near a road, and hop now and
then. A player that comes that near sends the flock up within half a second, and it circles until 9
seconds have passed without a player there. The others stay on the wing over their home, where
butterflies wander from flower to flower. A flyer steers with a limited turn of speed toward its place
on the circle, beats its wings harder uphill and glides in between. Flyers of the day shrink away as it
gets dark.

A flock moves within 90 m of the camera, and a flyer draws within 150 times its span, between 26 and
120 m. They share one mesh of 9,000 corners at most, which the client rewrites once a frame.

## Landmarks

`BuildLandmark` (`client/scenery/landmarks.h`) builds the `landmarks` of a land into its chunks, where the
sun, the shadow map and the water's reflection treat them as the rest of the land. A lighthouse's
windows and lamp light up at night as the town's windows do, and `DrawBeams` draws its two shafts of
light, which add to what's behind them and turn once in 18 seconds. The basalt columns are the
`BasaltColumns` of `client/scenery/basalt.h`, which the crossings stand on too.
