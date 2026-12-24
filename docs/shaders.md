# Shaders

The client's shaders are GLSL 3.30 files in `client/shaders`, a `.vert` or a `.frag` each, named
after what draws with them, such as `world.frag` for the ground, the trees and the figures,
`sea.vert` with `sea.frag` for the sea, and `fxaa.frag` for the last pass of the
post-processing. Until 0.118.27 they were string literals in the C++ files that load them.

- As the client builds, CMake runs `cmake/embed_shaders.cmake` over the folder, which writes the
  bytes of the files into arrays in `shaders.cc` in the build folder, compiled with
  `client/render/glsl.cc` into the library `nanommo_glsl`. A browser or a phone carries its shaders
  in the client this way, as a computer does. `EmbeddedGlsl("world.frag")` gives a file's text by
  its name, and a saved or added file builds `shaders.cc` again at the next build.
- `LoadGlslFiles(vertex, fragment)` loads a pair by their names through `LoadGlsl`, which heads
  them for a browser or Android, and takes raylib's own shader for a null name, as the
  post-processing does for its vertex shader. The renderer, the sky, the sea, the weather, the fx,
  the post-processing and the reinforcement learning viewer (`tools/reinforcement-learning/view.cc`)
  load theirs this way.
- With `--watch`, the client reads the shaders from the `client/shaders` beside the content folder
  it watches, such as `data`, and looks at their modification times twice a second. Once a `.vert`
  or `.frag` there is saved, the renderer, the sky, the weather and the post-processing load theirs
  again, and the fx and the land's sea are made anew with theirs, while the game runs.
- A pair that doesn't compile is named on standard error, and the client loads the last text of its
  files that compiled in its place, or the one built into the client, which keeps the game drawing
  while the file is fixed.
- A line `#include "wires.glsl"` in a shader stands for the text of that file from the same folder,
  which `WithIncludes` puts in its place before the shader is compiled. The files shared this way
  end in `.glsl`, are embedded with the others, and are watched with them.
- In VS Code, the extension `slevesque.shader` (Shader languages support for VS Code) colours the
  GLSL in these files.

Tests check that the build embeds `world.frag` as the file has it and that an include line becomes
the file it names (`client/render/glsl_test.cc`).

## What's in the folder

A pair of a `.vert` and a `.frag` draws something, and a `.glsl` is a part that others include.

| Files | What they draw | Loaded in |
|---|---|---|
| `world.vert`, `world.frag` | The ground, the trees and the buildings, with the light, the shadows and the fog | `client/render/renderer.cc` |
| `instanced.vert`, `instanced.frag` | Figures and small meshes, many in a draw | `client/render/renderer.cc` |
| `depth.frag`, `instanced_depth.vert` | The shadow map | `client/render/renderer.cc` |
| `bark.vert`, `bark.frag` | Trunks and branches, in the coordinates of their wood | `client/render/renderer.cc` |
| `parting.frag` | What gives way between the camera and the player | `client/render/renderer.cc` |
| `submerged.vert`, `submerged.frag` | Figures under water, seen from above it | `client/render/renderer.cc` |
| `cells.vert`, `cells_instanced.vert`, `cells.frag`, `slats.vert`, `slats.frag` | The cells of corruption on ground and bodies, and the fog over corrupted ground | `client/render/renderer.cc` |
| `glow.vert`, `glow.frag` | The light of lamps and fires, added up into a picture of the land from above | `client/render/glow.cc` |
| `bright.frag`, `spread.frag`, `shafts.frag`, `combine.frag`, `fxaa.frag` | The passes over the whole frame ([Post-processing](#post-processing)) | `client/render/postprocess.cc` |
| `sky.vert`, `sky.frag`, `clouds.vert`, `clouds.frag` | The sky with its sun, moon and stars, and the clouds | `client/scenery/sky.cc` |
| `whole.vert`, `shade.frag` | The shadows that clouds and floating islands cast on the land | `client/scenery/sky.cc` |
| `weather.vert`, `weather.frag` | Rain, ash and sparks | `client/scenery/weather.cc` |
| `sea.vert`, `sea.frag` | The sea, colored by its depth | `client/scenery/sea.cc` |
| `fall.vert`, `fall.frag` with `fall.glsl`, `spill.vert`, `spill.frag` | Waterfalls, brooks, and the water of fountains | `client/scenery/falls.cc`, `spills.cc` |
| `grass.vert`, `grass.frag`, `plants.vert`, `plants.frag` | Blades of grass, and the undergrowth | `client/scenery/grass.cc`, `undergrowth.cc` |
| `castle.vert`, `castle.frag` | Castles, whose walls take their stones from `masonry.glsl` | `client/scenery/castle/castle.cc` |
| `knot.vert`, `knot.frag` | The magic of a gate | `client/scenery/knots.cc` |
| `strokes.vert`, `strokes.frag` | Brush strokes, flames, sparks and tears of the skills | `client/figures/strokes.cc` |
| `billows.vert`, `billows.frag`, `billows_torn.frag`, `billows_shadow.frag` | Clouds of smoke and dust | `client/figures/billows.cc` |
| `pieces.vert`, `pieces.frag` | Pieces that fall off monsters | `client/figures/pieces.cc` |
| `print.frag` | The pictures of items, printed on paper | `client/figures/item_previews.cc` |
| `chalk.frag`, `chalked.frag`, `smoke.frag` | Announcements, the map and the smoke behind the text of the HUD, in chalk | `client/ui/announcements.cc`, `client/ui/looks/` |
| `spider.vert`, `spider.frag` | The spider in the viewer for reinforcement learning | `tools/reinforcement-learning/view.cc` |

| Shared part | What it has | Included by |
|---|---|---|
| `style.glsl`, with `flat.glsl`, `print.glsl` and `paint.glsl` | The [art styles](art-styles.md) | The shaders of the world, the sky, the sea and the plants |
| `finish.glsl` | The lines and the colors a style lays over the whole frame | `combine.frag` |
| `wires.glsl` | The world as its triangles, for [Stats for nerds](frame.md#stats-for-nerds) | The shaders of the world, the sky, the sea and the plants |
| `instances.glsl` | The matrices and looks of what's drawn many times | The `instanced` shaders, `cells_instanced.vert` and `submerged.vert` |
| `round.glsl` | The rounded normal of a corner | `world.vert`, `instanced.vert` |
| `bark.glsl`, `masonry.glsl`, `light_net.glsl`, `parting.glsl`, `cells.glsl`, `billows.glsl` | One subject each, which are bark, castle stone, light under waves, giving way to the camera, corruption and smoke | The shaders above |

## Post-processing

The client draws the world into a render texture and puts it on screen under the GUI, as raylib's
[post-processing example](https://github.com/raysan5/raylib/blob/master/examples/shaders/shaders_postprocessing.c)
does, which lets shaders work on the whole picture (`client/render/postprocess.h`).

- OpenGL keeps texture rows bottom up, and the frame is drawn with a negative height to flip it.
- The sea and the fx leave the frame see-through, and the final shader writes it opaque, since
  blending would let an older picture show through.
- The frame is the screen's size in pixels (`GetRenderWidth`, `GetRenderHeight`), fitted to its
  points, since a frame in points looks coarse on a high-DPI screen. A render texture has one sample
  per pixel, and the window doesn't request multisampling, which would smooth the GUI alone.
- Bloom spreads light around what's brighter than the screen shows. The frame holds a half float per
  channel, where raylib's render textures stop at white with eight bits. The bloom keeps what's past
  white at half size, halves it four more times down to 1/32 of the screen, and adds the levels back
  up from the smallest, spreading each over nine pixels as it doubles. A quarter of it goes over the
  frame by default, with each biome's `glow` in the [world file](world.md#biomes) setting its share,
  how far short of white a colour still blooms (`soft_bloom`) and how wide it spreads
  (`bloom_reach`), for a softer, wider glow. raylib's example blurs the whole picture over the
  original, which washes it out.
- Light shafts streak from the sun past the trees, through mist and over the edges of hills, as a
  radial blur in `shafts.frag`. Each pixel of a frame a quarter as wide and high takes 64 steps of the
  frame towards where the sun is on screen, keeping what's bright and near the sun and fading with
  each step, and the combine shader adds it in the colour of the sunlight. They fade out as the sun
  leaves the screen, over half a screen past its edge, and as it sets, which leaves the moon without
  them.
- The world shader lights a pixel with a fill from the sky above and the ground below, blended by its
  normal, where it used to have one flat ambient colour. The sky's share is cool and turns blue at
  night, and the ground's is warm with the sunlight it bounces up, which colors the shadows.
  `Paint` in `client/scenery/daylight.h` warms the sunlight as the sun gets low, and the
  sun's light wraps a little past the side turned to it, which softens where light turns to shade.
- Figures, monsters and trees have a rim of light along their edges, in the colour of the sun and the
  sky, strongest with the sun behind them, at the strength of the biome's `glow.rim`. A low sun and the
  moon give two and a half times as much of it as a high sun, which keeps a dark cloak apart from the
  woods at night. Figures and monsters also have a soft shine where the sun comes off them to the eye.
  Leaves and a fir's needles are marked by an alpha of 252 and bark by 253, which the shader reads.
- A haze lies in hollows, thinning out to a third at the biome's `haze_height` over the sea and
  gathering with distance, and the fog and the haze take the sunlight's colour where the eye looks
  towards the sun, which gives distance layers of depth. The haze is up to two and a half times as thick
  in the bottom of a hollow, and it glows near fires and windows.
- Campfires, lit windows, a town's lanterns, a gate's magic, fireflies, the glows of skills and a sea of
  lava light the ground, the grass, the water and the figures near them. `GlowMap`
  (`client/render/glow.h`) draws the lights within 64 m of a point 24 m ahead of what the camera looks at
  into two half-float pictures of 256 pixels square seen from above, one square per light, adding them
  up. One picture holds the color that reaches each place, and the other where that light comes from
  on average, weighted by its brightness. The shaders read both once, which costs them the same for one
  light as for hundreds, and work out how far a face is turned to the light and how high it is over it.
  A light fades out over its reach and wraps a little round the side turned away, the campfires flicker
  out of step with each other, and a glowing sea lights what's low beside it in the colour of its
  shallows.
- A light shows its own color on land that has little of it. The shader mixes the color of the ground and of
  what stands on it 60% of the way to its brightness before a lamp lights it, since a green meadow would
  reflect hardly any of a fire's red, and a figure's 10% of the way, which keeps clothes in their colors.
- `GroundMap` (`client/scenery/ground_map.h`) is a picture of 512 pixels square of the whole land, worked
  out once as the land loads, that holds how much of the sky the leaves, roofs and walls over a place
  cover, how soon it has puddles, its height, and how far it lies under the ground within about 14 m of
  it. The world shader takes up to 25% of the sky's fill off flat ground under cover and 15% off what
  stands on it, fading from 1 m to 4.5 m over the ground, and darkens the foot of whatever stands up. That
  grounds trees, walls and figures without a screen-space pass.
- All of it works with cel shading, which puts the rim and the shine in flat bands like the sun's
  light.
- Lava and ooze add emission to the sun's light, strongest at wave tops, which takes them past white
  to bloom, as the fx do. A colour past white is scaled down to white by its brightest channel,
  since clipping channels apart turns a bright orange yellow.
- A biome's sea can have a `crust` ([world file](world.md#biomes)), which the sea's shader draws as
  plates cut by cell (Worley) noise, the cell of the nearest of points scattered one to a cell. They
  drift with the flow, finer cracks cross them, and their seams of molten rock glow past white into
  the bloom and open wider where the waves crest. Bubbles rise one at most to each 4 m square and
  burst at the end of their round, and the weather spits sparks from them, worked out from the same
  hash and clock on the CPU (`BubbleIn`, `client/scenery/sea.h`).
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
  the arc of its middle, 0.42 of its width deep, which fills out over the first 1.6 m and spreads into
  foam over the last 1.3 m.
- `Strands` in `fall.glsl` gives the ridges and the clumps of water that come down them. `fall.vert`
  moves the body in and out along its normals by it, and `fall.frag` turns the normal by its slope,
  shades the furrows and puts strokes of foam on the ridges.
- The strokes move along the flow by how long the water takes to come to each point, which stretches
  them as the water speeds down the fall. Lava and ooze glow under plates of crust that the fall tears
  apart, in the colors of the land's sea.
- Where a fall's stream goes in, it drops a ring on its pool each 0.3 s, as wading does, and the
  weather draws drops and puffs of mist off water, and sparks off lava and ooze, with the weather
  turned off too. A fall of lava or ooze lights its cliff and its pool with a point light reaching
  12 m, and the rush of a fall is heard within 36 m of where it lands, as splashing and rain on
  water, or as louder lava with crackling.
- The magic of a gate lights its platform and the ground round it in the color of its strands, from
  one point light per gate in the middle of the knot, which reaches 9 m, flickers and shines from
  0.7 by day to 2.6 beside an angry one by night (`Knots::Lights`).
- Water glitters on the way to the sun or the moon, and to the fires by the shore. `sea.frag`
  reflects the way to the camera off four small waves that it adds, which lean different ways, and
  raises how closely it meets the light to a high power, which breaks the path into sparks. Foam
  runs along the shore in a laced line that comes and goes.
- Heat shimmers over lava. Before drawing its own colours, the sea's shader draws into an eight-bit
  heat frame that shares the frame's depth, writing which way and how much the air over each of its
  pixels bends, fading out past 25 m. The final pass moves where it reads the frame by up to 0.4% of the screen,
  by the strongest heat at the pixel or a little way below it, so the air over the lava wobbles too.
- The sun's shadows come from a shadow map, as in raylib's
  [shadow map example](https://github.com/raysan5/raylib/blob/master/examples/shaders/shaders_shadowmap.c).
  Before the world is drawn, the hills, trees, stones and figures near the camera are drawn from the
  sun, with an orthographic projection, into a depth texture of 2048 texels square (1024 in a
  browser or on a phone). It covers 48 m across the sun's view, or up to 96 m with the camera far out,
  and `SpanOf` centers it ahead of what the camera looks at by as much as keeps the ground at the lower edge
  of the screen in the map. It moves by whole texels so that shadow edges stay put as the camera moves. The world's
  own shaders draw it, which poses the figures' shadows with the same bones as the figures, and the
  shadow of a body that crumbles sinks into the ground as it goes. The fragment shader reads the map
  through a shadow sampler, whose linear filter compares a depth with the four texels round a point and
  blends the answers. It reads 4 points of a disc of 8 cm radius, turned by an angle that changes from
  pixel to pixel, and where some are lit and some are not, 12 more (4 in a browser or on a phone) on a
  golden-angle spiral, which gives a shadow a soft edge about 16 cm wide.
  The depth a point is compared with is the one the surface has there, found from how its depth in
  the map changes between neighbouring pixels, with 2 cm to spare, which keeps a surface from
  casting stripes of shadow on its own face. A face turned nearly edge on to the map's sun fades out
  of the map's shade, since the map holds its flat triangle while the light follows the normals
  smoothed between triangles. The map is cast from the sun while it's 27° up or higher, and below
  that from a sun on the same way across the ground lifted to 27° (`ShadowSun`), which keeps a
  shadow within about twice the height of what casts it, as games keep them. The faces are shaded from
  there too, while the light's colour follows the real sun. The shadows fade out towards the map's edge
  and, smoothly, as the sun goes down from about 6° to about 1° above the horizon, and they
  multiply with the clouds' shadows. A figure keeps a lighter dark patch at its feet, which is as
  dark as before when shadows are off. Water takes the shadows of what stands over it from the same map
  with four reads (`Sunned` in `sea.frag`), at a place that the slope of its waves moves, which gives the
  shadow a wavering edge. A shadow leaves 55% of the light on the water.
- Water mirrors what stands round it. After the shadow map, `Renderer::DrawReflections` draws the
  world from the camera turned upside down under the water (`Mirrored`,
  `client/render/reflections.h`), into a half-float picture half as wide and high as the frame, which
  comes out turned left to right and so keeps the fronts of its triangles. The near side of the
  projection lies along the water (`CutBelow`), which leaves out what's more than 12 cm under it. The picture holds the sky, the hills with their
  trees and buildings, a fall, and within 40 m the campfires, the figures, their pets and
  mounts, while the rain and the glow of skills stay out. `Sea::Shows` skips what would be mirrored
  where the ground is dry, and the pass is skipped where the camera has no water in its view, or the
  land has lava or ooze, whose crust hides a mirror. The fog in the picture starts and ends at 0.7 of
  its distance. `sea.frag` reads the picture where the smooth slope of its waves, a fifth as steep,
  turns the way to a point 10 m off, with less of a bend within a tenth of the picture's edges, and
  mixes it in where the sky's colors go without it, a little more strongly.
- The combine pass grades the frame in the colours of its land. Each biome in the
  [world file](world.md#biomes) gives a `grade` by day and a `night_grade`, whose `lift` raises the
  shadows towards a colour, `gamma` bends the middle tones and `gain` scales the whole, as
  `gain * (c + lift * (1 - c))` raised to `1 / gamma`, per channel. `Paint` turns between them by how
  dark the hour is, which gives the Ashlands purple shadows, the Crypt cold ones and nights a cooler
  blue. A grade's `vibrance` then moves colors away from grey, the dull ones the most, which leaves
  faces and what's bright already as they are, and its `contrast` mixes in a curve that darkens the
  shadows and brightens the lights. The grade is five uniforms and a few instructions per pixel, over the
  world alone, since the interface is drawn after it.
- A pixel that's far past white is mixed up to halfway to white, which gives a fire, the sun and a bolt a
  pale core in a colored glow.
- A heavy blow jolts the frame (`Renderer::Jolt`). A hit that takes a quarter or more of the player's
  health, or the special of a boss that lands within 2 m of them, darkens the edges of the screen
  towards a deep red and pulls red and blue apart from the middle outwards, by up to 1.4% of the
  frame at its corners, fading out over 0.45 s. The Heavy blows setting scales it down to off, together
  with the shake of the camera ([Moves and fx](figures.md#moves-and-fx)).
- The front of a `SHOCK` bends what is behind it by up to 1.5% of the frame, less for other players in a
  crowd.
- FXAA (Timothy Lottes' fast approximate anti-aliasing) is the last pass. The frame and its bloom go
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

The client keeps them with the sound settings in `settings.txtpb` (see [Music](sound.md#music)).
