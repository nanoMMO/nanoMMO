# Art style

The world is drawn as a woodblock print. A surface lies in flat color, in the light or in the shade, with
fine lines along figures, buildings and trees. A land with inks is pulled to a few colors, the edge of a
shade is cut into strokes, the sky is wiped down from the top of the picture, and mist is left as bare
paper.

`kStyle` in `client/render/style.h` has the numbers for the light, the shade, the lines and the colors.
`ShadeStyle` works out the light of the hour from them and sets the uniforms of the shaders of the
ground, the figures, the grass, the undergrowth, the sea, the sky and the clouds, whose names start with
`style`. These shaders include `style.glsl` and call the functions in it near the end.

| Shader | Calls | For |
|---|---|---|
| `world.frag` | `StyleFacing`, `FlatSurface`, `FlatFog`, `StyledMark` | The normal to light by, the color of the surface, the fog in layers, and the alpha that marks leaves for the lines |
| `grass.frag`, which `plants.frag` shares | `StyledGrass`, `StyledLog`, `kGrassMark` | The color of a blade or a plant, the bark of a log over it, and the alpha that keeps the lines off them |
| `sea.frag` | `FlatWater`, `StyledWaterMark` | The color of the water, and the alpha that keeps folds off the waves |
| `fall.frag` | `PrintBands`, `PrintStrokes` | The water of streams, brooks and falls, with strokes that widen with the speed of the water |
| `spill.frag` | `PrintStrokes` and the inks | The strokes and rings of a fountain's water |
| `sky.frag` | `FlatSky` | The steps of the sky and the banks of cumulus |
| `clouds.frag` | `FlatCloud` | A cloud over the land |
| `combine.frag`, `portrait.frag` | `Finished` | The lines, the paper and the strength of the colors, for the frame and for the figure on the character page |

- `world.frag` hands `FlatSurface` the light of the fires, the lamps and the glow of the surface as
  `lamps`, and what a window, a bulb, a star or an ember shines with as `aglow`.
- `finish.glsl` has what happens to the whole frame. `combine.frag` calls it as `Finished` after the bloom
  and the grade of the land, and `PostProcess` keeps the depth of the frame as a texture for it. `ShadeFinish`
  (`client/render/finish.h`) sets the uniforms from a frame, a camera and an atmosphere.
- In the view for nerds ([The world as wires](frame.md#the-world-as-its-wires)), `Finished` leaves a pixel
  as it is where the wires stand alone.
- The figure on the character page is a `Portrait` (`client/render/portrait.h`). It draws the figure with the light
  of the Meadows at twice the size of the picture, gives it lines and paper through `Finished`, and takes the mean
  of 2x2 pixels, which smooths the edges. The picture is 82% as high as the screen and at most 1200 pixels.
- Ink can't part a black coat from the dark page, which is why the outline of a `Portrait` is a light contour in the
  color that `print.frag` gives the items, at 0.22% of the picture's height. The ink stays inside, at half the width
  it has in the world, since a line on both sides of a blade 1% as wide as the figure would cover the color of the blade.
- The preview of the skill designer takes the same light, without the lines and the paper. The strokes and
  pieces of skills ([Moves and fx](figures.md#moves-and-fx)) keep their separate shaders.

## Quality

The graphics part of the Settings tab has a choice for how much is drawn, which `DrawingOf`
(`client/render/graphics.h`) turns into the parts below. The window for nerds turns single parts off, for a
comparison of what they cost.

| Quality | Bloom and shadows | Grass | [Leaves on trees](scenery.md#leaves-on-the-trees) | Light shafts, soft light and reflections | The fog is full by |
|---|---|---|---|---|---|
| Low | Off, with a dark disc under a figure | Fewer blades, over a shorter distance | Off | Off | 180 m |
| Medium | On | Fewer blades, over a shorter distance | Fewer, up to 60 m away | Off | 240 m |
| High | On | Full | Full, up to 120 m away | On | The distance that the biome sets |

![The graphics part of the Settings tab, with the quality, the resolution and the frame rate](screens/settings.webp)

The resolution, from 50% to 100% of the screen, holds for the world alone, with the lines on it. The
interface is drawn over it at the full resolution. The frame rate is 60 or 30 a second.

The same choices are behind Graphics on the login screen. Until a player changes one of them, the client goes by
what it finds out about the machine (`GraphicsFor`).

![The login screen with the Graphics panel open, which has full screen, the quality, the resolution and the frame rate](screens/login-graphics.webp)

| The machine | Quality | Resolution | Frames a second |
|---|---|---|---|
| Draws in software | Low | 50% | 30 |
| Has a small GPU, as a Raspberry Pi or an older phone | Low | 60% | 30 |
| Is a browser on 4 GiB of memory or two cores | Low | 80% | 60 |
| Is a phone, a browser, or a computer with a GPU inside the CPU | Medium | 100% | 60 |
| Is another computer | High | 100% | 60 |

A page draws up to two pixels per point (`kPixelRatio` in `client/platform/window.cc`), where a phone may have
three. The interface has all of them, while the resolution of the world goes by the GPU.

| A page at two pixels per point | Resolution of the world | World pixels, next to one per point |
|---|---|---|
| Apple's M series, an RTX or a Radeon RX | 100% | Four times as many |
| Another GPU on Medium | 70% | Twice as many |
| Another GPU on Low | 50% | About the same |

Safari names all of Apple's GPUs `Apple GPU`, which puts a Mac with an M series chip in the second row there.

The settings keep the pixels per point that they were chosen at (`GraphicsSettings::density`). On a screen with
another number of them the client picks again, and a choice of the player keeps the pixels per point it had
(`AtDensityOf`).

![The login screen on a Retina screen, at one pixel per point on the left and at two on the right](screens/web-density.webp)

`SlowFrames` then turns a pick of the client down by a step when a stretch of six seconds stays under 70% of the
frame rate, and an announcement tells the player. A choice of the player stays as it is.

## Light and shade

`LightOf` works out the light and the shade from the atmosphere of the hour, which gives a land and an
hour their pair of colors.

| Part | What it is |
|---|---|
| Light | `sun` of the sun's light, 80%, with what the sky gives a face turned up |
| Shade | `shade_depth` of the light, 62%, turned `shade_turn`, 42%, of the way to a violet (0.42, 0.36, 0.92) that takes `shade_sky`, 30%, of the color of the sky overhead |
| Under a high sun | The violet gives way to slate (0.44, 0.46, 0.58) as the sun climbs from 12° to 30° (`HighSun`), and comes back toward the evening |
| Under a ceiling of cloud | The shade closes on the light as the sun's share of the light falls from 45% to 10%, down to 30% of the usual depth and turn, while `InkOf` takes 15% of the color and 20% of the brightness out of the inks. `styleSoft` tells the shaders, and `FlatOpen` leaves 16% of a shadow and `FlatShade` 45% of the step between the light and the shade, while `PrintHue` lets the greens keep 55% as much of their hue |
| In the rain, by day | `gloom` is 0.5 in rain and 1 in a storm, where `InkOf` takes another 25% of the color and 10% of the brightness and turns the inks toward blue |
| Under a moon | The light gives up `calm`, 50%, of the color and 15% of the brightness as it dims from 0.75 to 0.3, since a wall in full moonlight would glow blue |

At night the light and the shade are both dark and close to each other, which would leave a hill in one flat
tone. The shaders bring the contrast back under a moon, by the share of moonlight in `stylePrint.w`.

| Part | By moonlight |
|---|---|
| Pools of light | `FlatPools` in `flat.glsl` multiplies the light on the ground and the grass by noise in three steps, from deep blue (0.6, 0.68, 0.84) to silver (1.62, 1.6, 1.5). The pools are some 30 m wide, and drift at 0.6 m a second as if thin clouds passed the moon. Snow and plaster stop at 0.8 in them, short of white. They fade as the moon goes down, from 16° to 2° over the horizon |
| Hillsides | The ground is shaded as if the light came in low, with a height of 0.28 in the light direction where the sun stops at 0.45, which gives a hill a dark side |
| Patches of turf | The light and dark patches of `FlatPatch` are twice as strong |
| Autumn crowns | They keep 15% of their red (`FlatCrown`), since the ink of the accent glowed yellow against the dark |
| Figures | They take 30% of the pools, which keeps a player readable in a dark stretch |

## Light on figures

A figure has to belong to the land it stands in and still be the first thing that the eye finds. The colors come from
items and don't know the land, which leaves the light on the figure to do both.

| Land | Why the ground is dark | What a figure gets of the light |
|---|---|---|
| Meadows, Ashlands, Candlemere | The light of the hour is dim, and falls on figures and the land alike | All of it |
| Crypt | Dim light on gray stone, with torches on top | 85% to 95%, bluer than it came |
| Campus Martius | The rock and the paving are painted nearly black under a light of 85% of white | 50% to 63%, bluer than it came |

- `figure_light` of a biome ([Biomes](world.md#biomes)) has the share. `LandScene::OnFigures` applies it on top of
  what a castle takes off, and `Renderer::LightFigures` gives the result to the shader of the figures for each land.
- The light of fires, lamps and skills on a figure takes the same share (`Atmosphere::near_share`), since the dark
  ground around it gives back little of theirs too.
- The lobby of a battle has pale walls and leaves the figures in the whole light.
- `FiguresKeepToTheLightOfTheirLand` in `client/render/figure_light_test.cc` draws a player in the brightest uniform in
  each land, at noon and at night, and compares them with the ground behind them.

![Players of the three factions in Campus Martius, in the light of the land below and in the whole light above](screens/figure-light.webp)

## Dark days

Noon is dim enough for a lit window or a break in the clouds to stand out. The biome of a land sets the colors, the fog, the
lamps and the pools of sun ([Biomes](world.md#biomes)), while the sun, the shade and the corners of the
frame are the same everywhere.

| Part | By day |
|---|---|
| Inks | Those of the Meadows are 17% to 27% darker than the `hues` they print, under a sky of steel blue. A color finds an ink by the bright `hues`, because two dark inks lie so close to each other that a teal shop front would be printed in the blue of the sky |
| Sun | `SunAt` takes it no higher than 55°, where a shadow is 70% as long as what casts it is tall. Noon is 8° east of south, which keeps the shadows of the floating islands off the squares of the town |
| Pools of sun | `FlatPools` tints the light between broken clouds from a cool (0.66, 0.75, 0.86) to a warm (1.17, 1.11, 1.0), in the shapes of the pools of moonlight. They close as the sky clouds over, and a figure takes 30% of them |
| Lamps | Lanterns and windows burn at 45% of their light at night, and brighter in a storm |
| Fog | It begins 40 to 45 m from the camera and is full at 260 to 310 m |
| Corners | `corners` in `Style` takes 30% of the red and 21% of the blue out of the corners of the frame, which `combine.frag` fades in from the middle |

![The meadow north of Kindlewick at noon, with pools of sun on the grass, a hill in shade and mist toward the sea](screens/dark-day.webp)

## Rounded normals

The world is lit face by face, which a tone with a crisp edge would follow, one facet at a time. A
corner therefore carries a second normal and a second color in the second texture coordinates of the
mesh.

- `RoundNormals` (`client/render/triangles.h`) gives a corner the mean of the faces that meet at that
  place less than 66° apart, weighted by the corner's angle in each. A trunk of six sides and a rock
  come out round, while a wall keeps sharp corners. It gives the corner the mean color of those faces
  whose paint is close to that of the corner as well, which hides the tint that the ground has triangle by
  triangle and keeps a striped awning striped.
- `PackRounded` packs the two as whole numbers under 2^24, which a float holds exactly. The normal
  takes 12 bits each way of an octahedron's unfolding, the color 8 bits a channel, and a negative
  number marks hair. `round.glsl` unpacks them in `world.vert` and `instanced.vert` as `rounded`
  and `massed`, and a mesh without them gets the plain normal and color.
- A figure's parts take the normals of the shapes they were cut from, a limb's capsule, a ball or the
  skin's slope (`Builder` in `client/figures/figures.cc`). Hair leans 55% of the way to the
  normals of a ball about the head and takes the mean of the shades in it, which gives it one edge between
  light and shade. The color of a lock over that mean comes back as a factor on the result.
  `Characters::Joined` tints the packed colors as it tints an outfit's parts.
- A tree's leaves are one crown. `AddFaces` (`client/scenery/trees.cc`) gives them the normals of a
  ball about a point a third of the way up the crown, in the mean of their colors
  (`Triangles::Ball`).
- A mesh with indices, such as a cloak or a waterfall, keeps the normals it has.

## Flat color

`flat.glsl` draws a surface in the color it has in the light or in the shade.

| Part | How it's drawn |
|---|---|
| Land and buildings | Lit by the sun's direction, with the shadow map's shadows as crisp shapes. Ground that faces up is in three tones, in patches about 13 m across, and wet ground is 38% darker. The corners of the mesh hold the color of the ground 2 m apart, and the fade between two of them is drawn as shapes (`FlatSteps`), with earth ending on turf at one ragged line and getting lighter in five steps for each doubling. Earth and turf have damp and dry patches from two noises, 7 m and 1.7 m across, and earth has grit within 10 to 30 m of the camera (`FlatGround`). Stone and planks, which have little hue or tones already, are left as they are |
| Figures | Lit from the side, by a light that leans to the camera, which leaves about two thirds of a figure in the light and runs the shade down the side of a face. One read of the shadow map, 0.7 m toward the sun, says whether the figure stands in the sun, which keeps the shadows of hair and limbs off it. In a shadow, the light side keeps half of the way from the shade to the light (`kFigureInShade`), which sets it off from the ground there. A figure has no highlight along the outline, since the land around it has none. Hair is matte, with lighter and darker locks (`ToneOf` in `client/figures/hair.cc`) and a line between them. Creatures are matte (`kMatte` in `client/figures/characters.cc`), with their colors held to 86% of white (`kMostMatte`), under what blooms, which keeps a halo off pale bone and shell |
| Clothes, weapons and bone | The figure's colors times the marks of wear (`wear.glsl`), within 14 to 30 m of the camera, which leave skin and hair clean. Cloth, leather and steel have different ones ([Wear](figures.md#wear)) |
| Trees | A crown is in two tones of a fresher green, lit from the sky, with an edge clumped by noise. The [leaves](scenery.md#leaves-on-the-trees) are in the same two tones, each lit as a part of the crown (`FlatLeaf`), and an autumn crown has gold among the rust. It is printed in the ink of the accent with 85% of the hue of the leaves, since the bare ink is as red as a flag. The shadow map's shadows fall from trees and stay off them |
| Grass | A blade is the color of the turf under it, which is that of the blades without what sets one blade from the next, and takes the tone of the ground's patch, which makes a meadow one mass. Within 9 to 38 m of the camera, tall blades are darker toward the root and lighter toward the tip. The tips of one blade in three are lighter, one in fourteen is lighter from root to tip, and flowers keep their colors |
| Undergrowth | A plant is one mass in the color of the plant, in the light or the shade by the corner, and what glows on it keeps the color it has |
| Water | 40% of the way to four flat steps of the light on it, with white dashes across the camera's view that hold for 0.4 s each, more of them where the sun comes off the water |
| Sky | The gradient in three steps with soft edges, with two banks of cumulus along the horizon, white where the sun is on them and in one lavender tone elsewhere. They get no brighter than 2.2 times the `clouds` color of the land's sky, which turns them red over the Ashlands at night and dark blue over Campus Martius. A cloud is a mound of twelve stacks of discs with a flat foot, and `FlatBillow` swells their outline into lumps of two sizes. The lit side is what the shape leaves bare when moved from the sun, and the foot is in the shade from side to side |
| Clouds over the land and low over the sea | The same mounds as models, in the same two tones and without lines ([One kind of cloud](sky.md#one-kind-of-cloud)) |
| Fires and lamps | Their light thins out evenly over the whole reach (`FlatGlow`), at up to 0.15 of a white surface's light by day and 1.15 by night. On the stones of castles and forts it is as strong wherever a torch pushes the light of the sky back (`flatLeft`) |
| The night beside a lamp | `FlatBeside` turns up to 65% of the moonlight on stone and plaster to the hue of the lamp, since blue and orange would add up to pink, and up to 20% on cloth and paint, whose color counts for more |
| Windows, bulbs, stars and embers | What they shine with stays as it is |
| Distance | Past 90 m a surface goes to one tone, and the fog comes on in six steps, which sets far hills and trees apart as flat layers |

## Lines

`finish.glsl` draws the lines from the depth and the alpha of the frame.

- The depth that OpenGL keeps is even across a flat face however it leans, so twice a pixel's depth
  less the depths of the neighbors is zero on a face, and large where two faces fold or one thing ends before
  another. The shader turns it into how far the slope turns there, and draws a line past a turn of
  1.15, on the nearer side of a break.
- On a face seen at a flat angle a pixel covers a long stretch of it, and a turn of a few degrees there counts as
  much as the corner of a box. `FinishEdge` therefore divides the turn by how far the face leans away, from a lean of
  about 70° on. Without that, far cobbles and the rims of hills were hatched black.
- A fold that turns in, such as a wall's foot, takes a fainter line, and the far side of a break
  takes none.
- A line is a dark of the color under it with more color to it, 1.1 pixels wide on a frame 1,080
  high and up to 1.7 times that up close. It swells and thins along the way by a noise in the
  world, thins to 40% by 45 m and is gone by 90 m, which leaves far trees and clouds bare. In mist and
  rain it goes with the fog, and none is left once the fog hides half of a thing.
- The frame's alpha says what a pixel is. Grass and undergrowth write 0.25 and take no lines, for
  which they're drawn without blending. A crown and the leaves on it write 0.96, down to 0.66 for leaves past
  45 m, which weakens their lines. The ground writes 0.96 too, and the water at most 0.9 blended over the bed. They take
  lines where one thing ends before another and none at their folds.
- The ground is a grid of 2 m cells that is lit as if it were round. Lines at the folds would show the triangles on bare
  sand, which is why a triangle of the ground has an alpha for the kind of ground, 185 for soil (`kSoil`) and 186 to 246 for rock
  ([Rock on the hills](scenery.md#rock-on-the-hills)).
- What's see-through, such as the weather, the fires, the skills' strokes and the shadows under
  feet, is drawn with the alpha's writes off (`rlColorMask`), which keeps the marks under it.
- The lines come after the frame is whole. A line of something behind a skill's dust or smoke
  therefore shows through it.

## A woodblock print

The print adds inks, cuts, a sky and water to the flat color, in `print.glsl`. A land that has
`inks` in the biome (`docs/world.md`) hands them to the atmosphere, which carries them through the
day as it does the sky, and `PrintInks` pulls a surface's color to the ink of this hour whose color
in the `hues` of the biome is nearest. A color with little hue, such as stone, plaster and
snow, is printed from the shadow's block, thinned to bare paper for white. The block has the shadow's ink at
sunrise, at sunset and by moonlight, and is slate under a high sun, with 15% of the hue of that ink (`StoneInk`).
A color much darker than the ink for it has a little of the key ink over it. `PrintShade` makes the dark side of an ink. A color
with a hue is squared, which keeps grass green and a banner red in the shade, and stone
or snow takes the shadow's block. Leaves, turf and climbing plants keep 60% of the
hue that sets them apart from their ink (`PrintHue`), a third of that by moonlight, which is how the colors of
two species or two patches of grass come through one ink. Figures take less of the pull (`figure_inks`)
than the land (`inks`), which keeps players, monsters and items readable. What glows, such as a lit
window or a bulb, stays as the game lights it.

![The high street of Kindlewick at noon, with slate shade on the cobbles and the plaster, and lamps and shop windows lit](screens/shade.webp)

![The high street of Kindlewick at night, with crooked houses, shop signs and lanterns grown from a few numbers in a file](screens/high-street.webp)

`PrintCut` cuts the edge of a shade into tapered strokes. On a crown the strokes are placed by the place in the
world and on a trunk by the [bark](scenery.md#bark), which keeps them still on the surface from frame to frame.
The land has no strokes, since the shade of a cloud or a floating island fades out over several meters and would
stretch them into wedges. Figures have none either, since the folds of a cloak are too shallow for an edge and
would show the strokes as loose spots. `PrintSky` wipes the sky from a deep ink at the top of the picture down
to pale at the horizon, with the grain of the block in it, a band of the accent while the sun is low and a wide
moon by night. `StyledAir` turns the fog's color to the paper's, and the far land lies in four steps with mist
at the foot of what's far. `PrintWater` lays the water in bands of the sky's ink with ripples cut across it,
which are fixed to the water. By moonlight far water fades into the printed horizon at 86% of the brightness
(`PrintHaze`), since the fog of the night is darker than that sky. Far land keeps the dark fog and stands as a
silhouette. The line is in the key ink and changes in width along the way, and the frame takes
a trace of paper, which is fixed to the screen as the paper is.

A land without inks is drawn in flat color with the lines, the cuts, the paper and the clouds of the sky. The
Meadows have inks by day, at dusk and by night, and the other lands wait for theirs.

## Castles and crowns

The shader of a castle hands `FlatSurface` the stones as `masonry.glsl` lays and lights them. The shade
of a land is slate by day and violet toward the evening, since the light comes from the sky. A room is in the shade as a whole, and `StyleShade` in
`style.glsl` gives it a gray of the same brightness instead, by the share of the sky that reaches a wall
or a floor (`styleIndoors`). That gray is warm by day and near a torch, and blue in a dark corner at night
(`styleCold`). The torches and the windows then set how light it is, with the
[shadows of the furniture](castles.md) (`InRoom`).

The outline of a crown far away is the outline of the polygons, since `world.frag` is drawn without `discard` and a
fragment shader can't draw past the edge of a face. The [leaves](scenery.md#leaves-on-the-trees) break that outline
up within 120 m, as geometry and without a texture.

## What it costs

Measured on the M4 Pro at 2560x1440 in a street of the village at night with 100 characters in it, as GPU
time per frame over 16 rounds, the print took 8.8 ms with everything on and 6.2 ms with the parts of
Quality off. The largest single part is the match of a color against eight inks, which depends on the color
of a corner alone and can move to the vertex shaders.

## Checks

Tests check what the light and the shade are at noon, under a ceiling of cloud and under a moon, that the
fog of a land with inks fades to the paper of that land, and that low and high quality draw different frames
(`client/render/style_test.cc`). `client/ui/settings_test.cc` checks that a settings file from before
Quality still loads. `client/render/triangles_test.cc` checks what a corner packs and which faces round
together.
