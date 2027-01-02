# Shaders

The client's shaders are GLSL 3.30 files in `client/shaders`, a `.vert` or a `.frag` each, named
after what draws with them, such as `world.frag` for the ground, the trees and the figures,
`sea.vert` with `sea.frag` for the sea, and `fxaa.frag` for the last pass of the
post-processing.

- As the client builds, CMake runs `cmake/embed_shaders.cmake` over the folder, which writes the
  bytes of the files into arrays in `shaders.cc` in the build folder, compiled with
  `client/render/glsl.cc` into the library `nanommo_glsl`. A browser or a phone carries the shaders
  in the client this way, as a computer does. `EmbeddedGlsl("world.frag")` gives a file's text by
  the name, and a saved or added file builds `shaders.cc` again at the next build.
- `HandOverGlslFiles(vertex, fragment)` loads a pair by their names through `HandOverGlsl`, which heads
  them for a browser or Android, and takes `batch.vert` for a null name, as the post-processing does for
  the vertex shader. The client calls it from `Program`. `LoadGlslFiles` also waits for the compiler, for
  the viewer of reinforcement learning in `machine-learning/drawing.cc`.
- A class that draws with a shader owns it as a `Program` (`client/render/program.h`), which loads the pair, compiles
  it again for `--watch` and unloads it. `Set(name, value)` sets a uniform. It takes the GLSL type from the type of
  the value, looks up the place of a name once, and leaves out a value that the shader has already. Each shader has
  one object that sets the uniforms for that reason.
- The scenery of a land takes the programs from the `ProgramPool` of the renderer and gives them back as the land goes,
  with their uniforms set to 0. The next land then draws with shaders that are compiled already, which matters most in
  a browser. `--watch` empties the pool.
- Shaders compile side by side. Browsers and some desktop drivers compile on threads of the GPU process or the driver,
  and the main thread waits when it asks for a result. A `Program` hands the text over when it is made and asks at
  the first use (`PendingShader`). A land names the programs to `ProgramPool::Prepare` before the meshes are built
  (`ProgramsOf` in `client/render/land_scene.cc`), and the compilers work through them in the meantime. A new
  program of a land goes into that list, which the test `HandsItsProgramsToTheCompilerAhead` checks. With `--watch`
  each shader is asked about at once, which finds the broken ones. The shaders of the interface are handed over as the
  client starts (`looks::Shaders`).
- A driver finishes a shader at the first draw, and once more for another blending, color mask or format of the target.
  A variant of `world.frag` takes 90 to 250 ms that way in Chrome on an Apple M4 Pro. `Renderer::DrawAhead` draws a
  triangle without an area with the sky, the strokes and the shaders that the lands share, before the first land is
  built (`client/render/dry_run.h`). The GPU process of the browser finishes them while the page builds the land. A
  pass that draws with one of them in a new state needs it there as well.
- A question to the driver waits for all work of the GPU process, even one about the place of an attribute.
  `plants.vert` and `foliage.vert` name the places of theirs in a `layout`, which the vertex arrays repeat.
- `RendererPrograms` (`client/render/renderer_programs.h`) has the shaders that the lands share. Functions that give
  several shaders the same light, such as `SetAtmosphere` and `ShadeStyle`, take a `const Uniforms&`, which a
  `Program` is.
- With `--watch`, the client reads the shaders from the `client/shaders` beside the content folder
  it watches, such as `data`, and looks at their modification times twice a second. Once a `.vert`
  or `.frag` there is saved, the renderer, the sky, the weather and the post-processing load theirs
  again, and the fx and the land's sea are made anew with theirs, while the game runs.
- A pair that doesn't compile is named on standard error, and the client loads the last text of the
  files that compiled instead, or the one built into the client, which keeps the game drawing
  while the file is fixed.
- A line `#include "wires.glsl"` in a shader stands for the text of that file from the same folder,
  which `WithIncludes` puts in place of the line before the shader is compiled. The files shared this way
  end in `.glsl`, are embedded with the others, and are watched with them.
- In VS Code, the extension `slevesque.shader` (Shader languages support for VS Code) colors the
  GLSL in these files.

Tests check that the build embeds `world.frag` as the file has it and that an include line becomes
the file it names (`client/render/glsl_test.cc`). `EachShaderCompiles` compiles
them with the driver of the computer, which takes more than a browser does. WebGL refuses a struct
that is picked with `a ? b : c`, for example, and the browser then leaves out all that the shader
draws. `NoStructIsChosenByATernary` looks for that one, and the rest shows in the console of the
[web build](web.md).

## What's in the folder

A pair of a `.vert` and a `.frag` draws something, and a `.glsl` is a part that others include.

| Files | What they draw | Loaded in |
|---|---|---|
| `world.vert`, `world.frag` | The ground, the trees and the buildings, with the light, the shadows and the fog | `client/render/renderer_programs.h` |
| `instanced.vert`, `instanced.frag` | Figures and small meshes, many in a draw | `client/render/renderer_programs.h` |
| `land_depth.vert`, `land_depth.frag` | The lands in the shadow map, with [light through the leaves](scenery.md#light-through-the-leaves) | `client/render/renderer_programs.h` |
| `instanced_depth.vert`, `depth.frag` | Figures and small meshes in the shadow map | `client/render/renderer_programs.h` |
| `bark.vert`, `bark.frag` | Trunks and branches, in the coordinates of their wood | `client/render/renderer_programs.h` |
| `parting.frag` | What gives way between the camera and the player | `client/render/renderer_programs.h` |
| `submerged.vert`, `submerged.frag` | Figures under water, seen from above it | `client/render/renderer_programs.h` |
| `cells.vert`, `cells_instanced.vert`, `cells.frag` | The cells of corruption on ground and bodies | `client/render/renderer_programs.h` |
| `glow.vert`, `glow.frag` | The light of lamps and fires, added up into a picture of the land from above | `client/render/glow.cc` |
| `batch.vert` | The rectangles and pictures of raylib's batch, for each fragment shader without a vertex shader | `client/render/glsl.cc` |
| `bright.frag`, `spread.frag`, `shafts.frag`, `combine.frag`, `fxaa.frag` | The passes over the whole frame ([Post-processing](#post-processing)) | `client/render/postprocess.cc` |
| `sky.vert`, `sky.frag`, `clouds.vert`, `clouds.frag` | The sky with the sun, moon and stars, and the clouds | `client/scenery/sky.cc`, `low_clouds.cc` |
| `whole.vert`, `shade.frag` | The shadows that clouds and floating islands cast on the land | `client/scenery/sky.cc` |
| `weather.vert`, `weather.frag` | Rain, ash and sparks | `client/scenery/weather.cc` |
| `sea.vert`, `sea.frag` | The sea, colored by the depth. `sea_joined.vert` and `sea_joined.frag` are the same with `JOINED` defined, for the waters of [joined lands](island.md#from-one-land-to-the-next) | `client/scenery/sea.cc` |
| `fall.vert`, `fall.frag` with `fall.glsl`, `spill.vert`, `spill.frag` | Waterfalls, brooks, and the water of fountains | `client/scenery/falls.cc`, `spills.cc` |
| `grass.vert`, `grass.frag`, `plants.vert`, `plants.frag` | Blades of grass, and the undergrowth. `grass_joined.vert` and `grass_joined.frag` have the grass of joined lands | `client/scenery/grass.cc`, `undergrowth.cc` |
| `foliage.vert`, `foliage.frag` | The [leaves on the trees](scenery.md#leaves-on-the-trees) | `client/scenery/foliage.cc` |
| `castle.vert`, `castle.frag` | Castles, whose walls take their stones from `masonry.glsl` | `client/scenery/castle/castle.cc` |
| `knot.vert`, `knot.frag` | The magic of a gate | `client/scenery/knots.cc` |
| `force_field.vert`, `force_field.frag` | The [force fields](factions.md#barriers) of Campus Martius, whose tiles the vertex shader moves | `client/figures/force_fields.cc` |
| `strokes.vert`, `strokes.frag` | Brush strokes, flames, sparks and tears of the skills | `client/figures/strokes.cc` |
| `billows.vert`, `billows.frag`, `billows_torn.frag`, `billows_shadow.frag` | Clouds of smoke and dust | `client/figures/billows.cc` |
| `pieces.vert`, `pieces.frag` | Stones, crystals and petals of skills, and what falls off monsters | `client/figures/pieces.cc` |
| `portrait.frag` | The figure on the character page, with the lines of the world and a light outline | `client/render/portrait.cc` |
| `print.frag` | The pictures of items, with a light outline for the dark windows | `client/ui/item_previews.cc` |
| `slab.frag` | The charred wood of the windows | `client/ui/looks/slab.cc` |
| `chalk.frag`, `chalked.frag`, `smoke.frag` | Announcements, the map and the smoke behind the text of the HUD, in chalk | `client/ui/announcements.cc`, `client/ui/looks/` |
| `spider.vert`, `spider.frag` | The creatures in the viewer for reinforcement learning | `machine-learning/drawing.cc` |

| Shared part | What it has | Included by |
|---|---|---|
| `style.glsl`, with `flat.glsl` and `print.glsl` | The [art style](art-styles.md) | The shaders of the world, the sky, the sea, the plants, and the stones and strokes of skills |
| `finish.glsl` | The lines, the paper and the colors of the whole frame | `combine.frag`, `portrait.frag` |
| `wear.glsl` | The [marks of use](figures.md#wear) on clothes, armor, weapons, hide and bone | `world.frag`, for figures |
| `wires.glsl` | The world as triangles, for [Stats for nerds](frame.md#stats-for-nerds) | The shaders of the world, the sky, the sea and the plants |
| `instances.glsl` | The matrices and looks of what's drawn many times | The `instanced` shaders, `cells_instanced.vert` and `submerged.vert` |
| `waves.glsl` | The three waves of the sea, and the shares of the waters of joined lands | `sea.vert`, `sea.frag` |
| `gusts.glsl` | The gusts of the [wind](scenery.md#wind) | `grass.vert`, `plants.vert`, `foliage.vert` |
| `lamps.glsl` | The light of [lamps, fires and spells](#post-processing) at a place | `foliage.vert`, `grass.vert`, `plants.vert`, `strokes.vert`, `pieces.frag` |
| `ground.glsl` | The height, the cover and the wetness of a land's ground at a place, and how the hills turn from the sun | `world.frag`, `grass.vert`, `plants.vert` |
| `round.glsl` | The rounded normal of a corner | `world.vert`, `instanced.vert`, `land_depth.vert` |
| `sway.glsl` | The swing of [lamps and signs](buildings.md#lamps-and-signs-in-the-wind) in the wind | `world.vert`, `land_depth.vert` |
| `crag.glsl` | The [rock of the hills](scenery.md#rock-on-the-hills) and the edge of the turf over it | `world.frag` |
| `bark.glsl`, `masonry.glsl`, `light_net.glsl`, `parting.glsl`, `cells.glsl`, `billows.glsl` | Bark, castle stone, light under waves, giving way to the camera, corruption and smoke, in that order | The shaders above |
| `stained.glsl` | The [stained glass](castles.md#drawing) of the castle | `masonry.glsl` |

## How water runs

The river, brooks, streams, falls and fountains are drawn with one kind of stroke, `PrintStrokes` in
`print.glsl`. It lays bare paper over the two blues of the water (`PrintBands`) in strokes that taper
at both ends, one to a cell of a grid. `sea.frag` keeps the grid still on the river and the sea, while
`fall.frag` and `spill.frag` move it by the time the water takes to come to a point (`flow.x`), which
stretches the strokes where the water speeds up.

A fall is the stream that feeds it at another speed. `Falls` stores the speed of the water with each
row of the mesh, as `fast` from 0 at 1.2 m/s to 1 at 15 m/s (`FastAt`), and the shader works out how
many strokes there are and how wide they get from it.

| Water | Speed | `fast` | Strokes |
|---|---|---|---|
| A brook on level ground, or the pool of a spring | 0.8 to 1.2 m/s | 0 | Thin, up to 2.6 pixels wide, in 45% of the cells |
| At the edge of a floating island | 3.2 m/s | 0.14 | Longer, with the first broad ones among them |
| 5 m down a fall | 9.5 m/s | 0.6 | Broad strokes and a third, paler blue |
| At the end of a long fall | 15 m/s | 1 | White over most of the width, with slots of blue |

White that lies in the shade is mixed with the blue of the sky. A stream over the ground is a sheet,
whose sides the shader trims at 85% of the width, ragged where it runs fast. The body of a fall begins
at that width and keeps the sides whole (`closed`), since a cut along them would leave the front and
the back as two sheets. The strokes are counted by the way around the body, depth included, which
keeps them as wide on the sides as on the front. Lava and ooze fall in the tones of
their melt, with scabs of crust that tear as they speed up. The falls write 0.96 into the frame's
alpha, which gives them an outline and keeps lines off the folds inside them. Water between the camera and the
player [gives way](buildings.md#what-gives-way-to-the-camera) and has no outline there.

![The fall of an island seen from the side, as one body of water with strokes around it](screens/island-side.webp)

## Post-processing

The client draws the world into a render texture and puts it on screen under the GUI, as raylib's
[post-processing example](https://github.com/raysan5/raylib/blob/master/examples/shaders/shaders_postprocessing.c)
does, which lets shaders work on the whole picture (`client/render/postprocess.h`).

- OpenGL keeps texture rows bottom up, and the frame is drawn with a negative height to flip it.
- The sea and the fx leave the frame see-through, and the final shader writes it opaque, since
  blending would let an older picture show through.
- The frame is the screen's size in pixels (`GetRenderWidth`, `GetRenderHeight`), fitted to the
  points, since a frame in points looks coarse on a high-DPI screen. A render texture has one sample
  per pixel, and the window doesn't request multisampling, which would smooth the GUI alone.
- Bloom spreads light around what's brighter than the screen shows. The frame holds a half float per
  channel, where raylib's render textures stop at white with eight bits. The bloom keeps what's past
  white at half size, halves it four more times down to 1/32 of the screen, and adds the levels back
  up from the smallest, spreading each over nine pixels as it doubles. A quarter of it goes over the
  frame by default, with each biome's `glow` in the [world file](world.md#biomes) setting the share,
  how far short of white a colour still blooms (`soft_bloom`) and how wide it spreads
  (`bloom_reach`), for a softer, wider glow. raylib's example blurs the whole picture over the
  original, which washes it out.
- Light shafts streak from the sun past the trees, through mist and over the edges of hills, as a
  radial blur in `shafts.frag`. Each pixel of a frame a quarter as wide and high takes 64 steps of the
  frame towards where the sun is on screen, keeping what's bright and near the sun and fading with
  each step, and the combine shader adds it in the colour of the sunlight. They fade out as the sun
  leaves the screen, over half a screen past the edge, and as it sets, which leaves the moon without
  them.
- The world shader lights a pixel with a fill from the sky above and the ground below, blended by the
  normal. The sky's share is cool and turns blue at
  night, and the ground's is warm with the sunlight it bounces up, which colors the shadows.
  `Paint` in `client/scenery/daylight.h` warms the sunlight as the sun gets low, and the
  sun's light wraps a little past the side turned to it, which softens where light turns to shade.
- Leaves and a fir's needles are marked by an alpha of 252 and bark by 253, which the shader reads.
- A haze lies in hollows, thinning out to a third at the biome's `haze_height` over the sea and
  gathering with distance, and the fog and the haze take the sunlight's colour where the eye looks
  towards the sun, which gives distance layers of depth. The haze is up to two and a half times as thick
  in the bottom of a hollow, and it glows near fires and windows.
- Campfires, lit windows, a town's lanterns, a gate's magic, fireflies, the glows of skills and a sea of
  lava light the ground, the grass, the water, the figures, and the stones and dust of skills near them.
  `GlowMap` (`client/render/glow.h`) draws the lights within 64 m of a point 24 m ahead of what the camera
  looks at into two half-float pictures of 256 pixels square seen from above, one square per light, adding
  them up. One picture holds the color that reaches each place, and the other where that light comes from
  on average, weighted by the brightness. The shaders read both once, which costs them the same for one
  light as for hundreds, and work out how far a face is turned to the light and how high it is over it. A
  light fades out over the distance it reaches and wraps a little round the side turned away, the campfires flicker out
  of step with each other, and a glowing sea lights what's low beside it in the colour of the shallows.
- The color of a light shows on land that has little of it. The shader mixes the color of the ground and of
  what stands on it 60% of the way to a gray as bright before a lamp lights it, since a green meadow would
  reflect hardly any of a fire's red, and a figure's 10% of the way, which keeps clothes in their colors.
- `GroundMap` (`client/scenery/ground_map.h`) is a picture of 512 pixels square of the whole land, worked
  out once as the land loads, that holds how much of the sky the leaves, roofs and walls over a place
  cover, how soon it has puddles, the height, and how far it lies under the ground within about 14 m of
  it. The world shader takes up to 25% of the sky's fill off flat ground under cover and 15% off what
  stands on it, fading from 1 m to 4.5 m over the ground, and darkens the foot of whatever stands up. That
  grounds trees, walls and figures without a screen-space pass.
- Lava and ooze add emission to the sun's light, strongest at wave tops, which takes them past white
  to bloom, as the fx do. A colour past white is scaled down to white by the brightest channel,
  since clipping channels apart turns a bright orange yellow.
- A biome's sea can have a `crust` ([world file](world.md#biomes)), which the sea's shader draws as
  slabs on a melt (`Lava` in `sea.frag`). The slabs are cells of Worley noise, whose straight cuts
  are bent by two value noises, and they drift with the flow. A slower noise, 37 m across on lava,
  opens and closes the cuts. Some stretches are closed crust with thin red cuts, and others are
  rivers and pools with slabs as islands.
- The melt is in four flat tones by the distance to the slabs, with streaks that run along the flow,
  and the hottest tone goes past white into the bloom. The slabs have folds in two tones, a glowing
  rim, and finer cuts that glow near the melt. The [print style](art-styles.md) leaves this surface
  as it is, since the inks go by hue and would give dark rock the orange of the melt.
- A slab that is less than about 33 pixels wide gives way to one twice as large (`kFinest`), and a
  cut thinner than a pixel is drawn a pixel wide and fainter, which keeps the lines from flickering
  toward the horizon.
- In the melt, bubbles rise one at most to each 4 m square and burst at the end of their round, and
  the weather spits sparks from them, worked out from the same hash and clock on the CPU
  (`BubbleIn`, `client/scenery/sea.h`).
- Whoever wades leaves rings on the water, players, NPCs and monsters alike, which the client works
  out from where it draws each figure, so the server sends nothing for them. `Wake`
  (`client/scenery/wake.h`) starts a ring where a figure steps in, another each 0.6 m it goes, and a
  faint one each 1.5 s it stands, stronger the deeper the water is up to 0.25 m. A ring spreads at
  0.7 m a second and lasts up to 7 s, less when it's weaker. The 96 newest within 60 m go to the
  sea's shader, which draws a line of foam round all of them together and a fainter one inside it,
  with each ring barely showing between. Whoever walks outruns the rings, and trails the two arms of a
  wake for about 12 m, while a diver leaves none. On lava or ooze it draws them as molten cracks through
  the crust.
- A lake with `lilies` in the world file has lily pads (`client/scenery/lilies.h`), placed from the seed
  in patches where the water is 0.3 to 1.5 m deep, some of them in bloom. `WaterAt` works out the height
  and the slope of the water under each as the shader does, which keeps them on the waves. A wader
  pushes them aside and they drift back, while a passing ring rocks them. The Meadows' lake has them.
- The stream of a fall ([Falls](island.md#falls)) is a sheet on the hill's top, 12 cm over the ground
  from up to 12 m behind the lip (`Falls`, `client/scenery/falls.h`). The fall is a closed body around
  the arc of the middle, 0.42 of the width deep, which fills out over the first 1.6 m, draws together
  by up to 22% as it speeds up and spreads into foam over the last 2.2 m.
- `Strands` in `fall.glsl` gives the ridges and the clumps of water that come down them, and `fall.vert`
  moves the body in and out along the normals by it. The inks follow [how water runs](#how-water-runs).
- Where a fall comes down on the sea or a lake, `Churned` in `sea.frag` draws foam round it. A white
  patch with surging lobes reaches 0.75 m out from the foot of the fall. Broken lines leave it every
  2 s, 1.1 m apart, and thin out over 6 m. Lava and ooze crack open along the same shapes. The shader
  has room for the 4 falls of a land (`Sea::set_plunges`).
- The weather draws drops and puffs of mist off the water at the foot of a fall, and sparks off lava and
  ooze, with the weather turned off too. A fall of lava or ooze lights the cliff and the pool with a
  point light reaching 12 m, and the rush of a fall is heard within 36 m of where it lands, as splashing
  and rain on water, or as louder lava with crackling.
- The magic of a gate lights the platform and the ground round it in the color of the strands with
  30% of white, from one point light per gate in the middle of the knot, which reaches 9 m, flickers
  and shines from 0.6 by day to 1.3 beside an angry one by night (`Knots::Lights`).
- Water glitters on the way to the sun or the moon, and to the fires by the shore. `sea.frag`
  reflects the way to the camera off four small waves that it adds, which lean different ways, and
  raises how closely it meets the light to a high power, which breaks the path into sparks. Foam
  runs along the shore in a laced line that comes and goes.
- Heat shimmers over lava. Before drawing the colours, the sea's shader draws into an eight-bit
  heat frame that shares the frame's depth, writing which way and how much the air over each of the
  pixels bends, fading out past 25 m. The final pass moves where it reads the frame by up to 0.4% of the screen,
  by the strongest heat at the pixel or a little way below it, so the air over the lava wobbles too.
- The sun's shadows come from a shadow map, as in raylib's
  [shadow map example](https://github.com/raysan5/raylib/blob/master/examples/shaders/shaders_shadowmap.c).
  Before the world is drawn, the hills, trees, stones and figures near the camera are drawn from the
  sun, with an orthographic projection, into a depth texture of 2048 texels square (1024 in a
  browser or on a phone). It covers 48 m across the sun's view, or up to 96 m with the camera far out,
  and `SpanOf` centers it ahead of what the camera looks at by as much as keeps the ground at the lower edge
  of the screen in the map. It moves by whole texels so that shadow edges stay put as the camera moves.
  `land_depth.frag` draws the lands into it and lets [light through the leaves](scenery.md#light-through-the-leaves).
  The shadows of figures are posed with the same bones as the figures, and the
  shadow of a body that crumbles sinks into the ground as it goes. The fragment shader reads the map
  through a shadow sampler, whose linear filter compares a depth with the four texels round a point and
  blends the answers. It reads 4 points of a disc of 8 cm radius, turned by an angle that changes from
  pixel to pixel, and where some are lit and some are not, 12 more (4 in a browser or on a phone) on a
  golden-angle spiral, which gives a shadow a soft edge about 16 cm wide.
  The depth a point is compared with is the one the surface has there, found from how the depth in
  the map changes between neighbouring pixels, with 2 cm to spare, which keeps a surface from
  casting stripes of shadow on the same face. Where the map's sun grazes a surface, the map's shade fades out,
  since the map holds flat triangles while the light follows the normals smoothed between them. The
  fade goes by the triangle's normal or the smoothed one, by whichever meets the sun more squarely
  (`Squarely`), so that a shadow crosses bumpy snow or a hill without a step at each triangle.
  The side of a hill that turns from the sun goes by the heights 2.5 m around a place, read from the
  [ground map](#post-processing) (`MeetsHill` in `ground.glsl`), because a steep hill has creases between the
  triangles of 2 m. It's as dark as the shadow that the hill casts, with the grass and plants, and near the
  edge of the light the shadow map is read up to 0.8 m over the ground, where the triangles leave no
  shade on one another.
  The map is cast from the sun while it's 27° up or higher, and below
  that from a sun on the same way across the ground lifted to 27° (`ShadowSun`), which keeps a
  shadow within about twice the height of what casts it, as games keep them. The faces are shaded from
  there too, while the light's colour follows the real sun. The shadows fade out towards the map's edge
  and, smoothly, as the sun goes down from about 6° to about 1° above the horizon, and they
  multiply with the clouds' shadows. A figure keeps a lighter dark patch at the feet, which is as
  dark as before when shadows are off. Water takes the shadows of what stands over it from the same map
  with four reads (`Sunned` in `sea.frag`), at a place that the slope of the waves moves, which gives the
  shadow a wavering edge. A shadow leaves 55% of the light on the water.
- Water mirrors what stands round it. After the shadow map, `Renderer::DrawReflections` draws the
  world from the camera turned upside down under the water (`Mirrored`,
  `client/render/reflections.h`), into a half-float picture half as wide and high as the frame, which
  comes out turned left to right and so keeps the fronts of the triangles. The near side of the
  projection lies along the water (`CutBelow`), which leaves out what's more than 12 cm under it. The picture holds the sky, the hills with their
  trees and buildings, a fall, and within 40 m the campfires, the figures, their pets and
  mounts, while the rain and the glow of skills stay out. `Sea::Shows` skips what would be mirrored
  where the ground is dry, and the pass is skipped where the camera has no water in view, or the
  land has lava or ooze, whose crust hides a mirror. The fog in the picture starts and ends at 0.7 of
  the usual distance. `sea.frag` reads the picture where the smooth slope of the waves, a fifth as steep,
  turns the way to a point 10 m off, with less of a bend within a tenth of the picture's edges, and
  mixes it in where the sky's colors go without it, a little more strongly.
- Houses and hills hide the water in many views of a town, where a mirror would draw the land a second
  time in vain. `Glimpse` (`client/render/glimpse.h`) counts the pixels of the water with
  an occlusion query around the draw, which the GPU answers a few frames later. The mirror is skipped while
  the water covers less than 0.1% of the frame, and the reflection fades in from there to 0.3%. A camera
  that has moved 1.5 m or turned 6° since the count gets the mirror without an answer, which keeps the
  reflection through a quick turn or a cut. OpenGL ES can't count pixels, and has the mirror in all views
  toward the water.
- The combine pass grades the frame in the colours of the land. Each biome in the
  [world file](world.md#biomes) gives a `grade` by day and a `night_grade`, whose `lift` raises the
  shadows towards a colour, `gamma` bends the middle tones and `gain` scales the whole, as
  `gain * (c + lift * (1 - c))` raised to `1 / gamma`, per channel. `Paint` turns between them by how
  dark the hour is, which gives the Ashlands purple shadows, the Crypt cold ones and nights a cooler
  blue. A grade's `vibrance` then moves colors away from grey, the dull ones the most, which leaves
  faces and what's bright already as they are, and the `contrast` mixes in a curve that darkens the
  shadows and brightens the lights. The grade is five uniforms and a few instructions per pixel, over the
  world alone, since the interface is drawn after it.
- A pixel that's far past white is mixed up to halfway to white, which gives a fire, the sun and a bolt a
  pale core in a colored glow.
- A heavy blow jolts the frame (`Renderer::Jolt`). A hit that takes a quarter or more of the player's
  health, or the special of a boss that lands within 2 m of them, darkens the edges of the screen
  towards a deep red and pulls red and blue apart from the middle outwards, by up to 1.4% of the
  frame at the corners, fading out over 0.45 s. The Heavy blows setting scales it down to off, together
  with the shake of the camera ([Moves and fx](figures.md#moves-and-fx)).
- The front of a `SHOCK` bends what is behind it by up to 1.5% of the frame, less for other players in a
  crowd.
- FXAA (Timothy Lottes' fast approximate anti-aliasing) is the last pass. The frame and the bloom go
  into an eight-bit picture at screen size, and a shader finds each edge's direction from the
  brightness around a pixel and blends along it.

| Graphics setting | Default |
|---|---|
| Bloom | on |
| Anti-aliasing | on |
| Shadows | on |
| Light shafts | on, and off on phones and in the browser |
| Soft light (the haze and the lights of fires, windows, gates and fireflies) | on, and off on phones and in the browser |
| Reflections (the land and the figures in the water) | on, and off on phones and in the browser |
| [Grass](scenery.md#grass) (Off, Low, Medium or High) | High, and Low on phones and in the browser |
| Heavy blows (the dark edges and split colors of a heavy blow, and the camera shake of skills) | 100% |

Less motion on the Accessibility page takes the heavy blows away and more
([Motion and flashes](accessibility.md#motion-and-flashes)).

The client keeps them with the sound settings in `settings.txtpb` (see [Music](sound.md#music)).
