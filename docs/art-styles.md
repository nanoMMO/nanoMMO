# Art style

The world is drawn as a woodblock print. A surface lies in flat color, in the light or in the shade, with
fine lines along figures, buildings and trees. A land with inks is pulled to a few colors, the edge of a
shade is cut into strokes, the sky is wiped down from the top of the picture, and mist is left as bare
paper.

`kStyle` in `client/render/style.h` has the numbers for the light, the shade, the lines and the colors.
`ShadeStyle` works out the light of the hour from them and sets the uniforms of the shaders of the
ground, the figures, the grass, the undergrowth, the sea, the sky and the clouds, whose names start with
`style`. These shaders include `style.glsl` and call its functions near their end.

| Shader | Calls | For |
|---|---|---|
| `world.frag` | `StyleFacing`, `FlatSurface`, `FlatFog`, `StyledMark` | The normal to light by, the color of the surface, the fog in layers, and the alpha that marks leaves for the lines |
| `grass.frag`, which `plants.frag` shares | `StyledGrass`, `StyledLog`, `kGrassMark` | The color of a blade or a plant, the bark of a log over it, and the alpha that keeps the lines off them |
| `sea.frag` | `FlatWater`, `StyledWaterMark` | The color of the water, and the alpha that keeps folds off its waves |
| `spill.frag` | `PrintDice` and the inks | The strokes and rings of a fountain's water |
| `sky.frag` | `FlatSky` | The steps of the sky and its banks of cumulus |
| `clouds.frag` | `FlatCloud` | A cloud over the land |
| `combine.frag` | `Finished` | The lines, the paper and the strength of the colors |

- `world.frag` hands `FlatSurface` the light of the fires, the lamps and the glow of the surface as
  `lamps`, and what a window, a bulb, a star or an ember shines with as `aglow`.
- `finish.glsl` has what happens to the whole frame. `combine.frag` calls it as `Finished` after the bloom
  and the grade of the land, and `PostProcess` keeps the depth of the frame as a texture for it.
- In the view for nerds ([The world as its wires](frame.md#the-world-as-its-wires)), `Finished` leaves a pixel
  as it is where the wires stand alone.
- The character preview of the bag takes the same light, without the lines and the paper. The strokes and
  pieces of skills ([Moves and fx](figures.md#moves-and-fx)) keep their separate shaders.

## Quality

The graphics part of the Settings tab has one choice for how much is drawn, which `DrawingOf`
(`client/render/graphics.h`) turns into the parts below. High is the default, and Medium is the default on
phones and in the browser. The window for nerds turns single parts off, for a comparison of what they cost.

| Quality | Bloom and shadows | Grass | Light shafts, soft light and reflections |
|---|---|---|---|
| Low | Off, with a dark disc under a figure | Fewer blades, over a shorter distance | Off |
| Medium | On | Fewer blades, over a shorter distance | Off |
| High | On | Full | On |

![The graphics part of the Settings tab, with the quality and the strength of the screen shake](screens/settings.webp)

## Light and shade

`LightOf` works out the light and the shade from the atmosphere of the hour, which gives a land and an
hour their pair of colors.

| Part | What it is |
|---|---|
| Light | `sun` of the sun's light, 80%, with what the sky gives a face turned up |
| Shade | `shade_depth` of the light, 70%, turned `shade_turn`, 42%, of the way to a violet (0.42, 0.36, 0.92) that takes `shade_sky`, 30%, of the color of the sky overhead |
| Under a ceiling of cloud | The shade closes on the light as the sun's share of the light falls from 45% to 10%, down to 30% of its depth and its turn, while `InkOf` takes 15% of the color and 20% of the brightness out of the inks |
| Under a moon | The light gives up `calm`, 50%, of its color and 15% of its brightness as it dims from 0.75 to 0.3, since a wall in full moonlight would glow blue |

## Rounded normals

The world is lit face by face, which a tone with a crisp edge would follow, one facet at a time. A
corner therefore carries a second normal and a second color in the second texture coordinates of the
mesh.

- `RoundNormals` (`client/render/triangles.h`) gives a corner the mean of the faces that meet at its
  place less than 66° apart, weighted by the corner's angle in each. A trunk of six sides and a rock
  come out round, while a wall keeps its corners. It gives the corner the mean color of those faces
  whose paint is close to its own as well, which hides the tint that the ground has triangle by
  triangle and keeps a striped awning striped.
- `PackRounded` packs the two as whole numbers under 2^24, which a float holds exactly. The normal
  takes 12 bits each way of an octahedron's unfolding, the color 8 bits a channel, and a negative
  number marks hair. `round.glsl` unpacks them in `world.vert` and `instanced.vert` as `rounded`
  and `massed`, and a mesh without them gets its own normal and color.
- A figure's parts take the normals of the shapes they were cut from, a limb's capsule, a ball or the
  skin's own slope (`Builder` in `client/figures/figures.cc`). Hair leans 55% of the way to the
  normals of a ball about the head and takes the mean of its shades, which draws it as one mass.
  `Characters::Joined` tints the packed colors as it tints an outfit's parts.
- A tree's leaves are one crown. `AddFaces` (`client/scenery/trees.cc`) gives them the normals of a
  ball about a point a third of the way up the crown, in the mean of their colors
  (`Triangles::Ball`).
- A mesh with indices, such as a cloak or a waterfall, keeps the normals it has.

## Flat color

`flat.glsl` draws a surface as its own color in the light or in the shade.

| Part | How it's drawn |
|---|---|
| Land and buildings | Lit by the sun's own direction, with the shadow map's shadows as crisp shapes. Ground that faces up is in three tones, in patches about 13 m across, and wet ground is 38% darker |
| Figures | Lit from the side, by a light that leans to the camera, which leaves about two thirds of a figure in the light and runs the shade down the side of a face. One read of the shadow map, 0.7 m toward the sun, says whether the figure stands in the sun, which keeps the shadows of its hair and limbs off it. A thin edge of light is on the sun's side and wider against the sun, and hair has a ragged band of light. Creatures are matte (`kMatte` in `client/figures/characters.cc`), without the edge of light and with their colors held to 86% of white (`kMostMatte`), under what blooms, which keeps a halo off pale bone and shell |
| Trees | A crown is in two tones of a fresher green, lit from the sky, with an edge clumped by noise. The shadow map's shadows fall from trees and stay off them |
| Grass | A blade is the color of its turf, which is the blades' own without what sets one blade from the next, and takes the tone of the ground's patch, which makes a meadow one mass. The tips of one blade in three are lighter, one in fourteen is drawn lighter along its length, and flowers keep their colors |
| Undergrowth | A plant is one mass in its own color, in the light or the shade by the corner, and what glows on it keeps the color it has |
| Water | 40% of the way to four flat steps of its light, with white dashes across the camera's view that hold for 0.4 s each, more of them where the sun comes off the water |
| Sky | The gradient in three steps, with two banks of cumulus along the horizon, white where the sun is on them and in one lavender tone elsewhere. A cloud is a mound of twelve stacks of discs with a flat foot, and its lit side is what its own shape leaves bare when moved from the sun |
| Clouds over the land | A ball in two tones |
| Fires and lamps | Their light goes on a surface as a pool of two flat steps, the outer one faint, at 0.06 and 0.4 of a white surface's light, and about twice as strong by night |
| Windows, bulbs, stars and embers | What they shine with stays as it is |
| Distance | Past 90 m a surface goes to one tone, and the fog comes on in six steps, which sets far hills and trees apart as flat layers |

![A mantis, a stag, a beetle and a skeleton with an edge of light in the upper row and matte in the lower one](screens/matte.webp)

## Lines

`finish.glsl` draws the lines from the depth and the alpha of the frame.

- The depth that OpenGL keeps is even across a flat face however it leans, so twice a pixel's depth
  less its neighbors' is zero on a face, and large where two faces fold or one thing ends before
  another. The shader turns it into how far the slope turns there, and draws a line past a turn of
  1.15, on the nearer side of a break.
- A fold that turns in, such as a wall's foot, takes a fainter line, and the far side of a break
  takes none.
- A line is a dark of the color under it with more color to it, 1.1 pixels wide on a frame 1,080
  high and up to 1.7 times that up close. It swells and thins along its way by a noise in the
  world, thins to 40% by 45 m and is gone by 90 m, which leaves far trees and clouds bare.
- The frame's alpha says what a pixel is. Grass and undergrowth write 0.25 and take no lines, for
  which they're drawn without blending. A crown of leaves writes 0.96, and the water at most 0.9
  blended over its bed, and both take lines where one thing ends before another and none at their
  folds.
- What's see-through, such as the weather, the fires, the skills' strokes and the shadows under
  feet, is drawn with the alpha's writes off (`rlColorMask`), which keeps the marks under it.
- The lines come after the frame is whole. A line of something behind a skill's dust or smoke
  therefore shows through it.

## A woodblock print

The print adds inks, cuts, a sky and water to the flat color, in `print.glsl`. A land that has
`inks` in its biome (`docs/world.md`) hands them to the atmosphere, which carries them through the
day as it does the sky, and `PrintInks` pulls a surface's color to the ink whose hue by day is
nearest, as that ink is at this hour. A color with little hue, such as stone, plaster and
snow, is printed from the shadow's block, thinned to bare paper for white, and a color much darker
than its ink has a little of the key ink over it. `PrintShade` makes the dark side of an ink. A color
with a hue is multiplied by itself, which keeps grass green and a banner red in the shade, and stone
or snow takes the shadow's ink. Figures take less of the pull (`figure_inks`)
than the land (`inks`), which keeps players, monsters and items readable. What glows, such as a lit
window or a bulb, stays as the game lights it.

![A wood at the edge of the Meadows, with grass and crowns in deep green shade, violet stone and a red banner](screens/shade.webp)

![The high street of Kindlewick at night, with crooked houses, shop signs and lanterns grown from a few numbers in a file](screens/high-street.webp)

`PrintCut` cuts the edge of a shade into tapered strokes. On a figure the strokes are placed by the
height of the corner before the bones move it, on a crown by the place in the world, on a trunk by
its [bark](scenery.md#bark), and on the land they sit on the edge of a cast shadow, which keeps them still on the surface from
frame to frame. `PrintSky` wipes the sky from its deep ink at the top of the picture down to pale
at the horizon, with the grain of the block in it, a band of the accent while the sun is low and a
wide moon by night. `StyledAir` turns the fog's color to the paper's, and the far land lies in four
steps with mist at the foot of what's far. `PrintWater` lays the water in bands of the sky's ink
with ripples cut across it, which are fixed to the water. The line is the key ink's and changes
its width along its way, and the frame takes a trace of paper, which is fixed to the screen as the
paper is.

A land without inks is drawn in flat color with the lines, the cuts, the paper and the clouds of the sky. The
Meadows have inks by day, at dusk and by night, and the other lands wait for theirs.

## Castles and crowns

The shader of a castle hands `FlatSurface` the stones as `masonry.glsl` lays and lights them. The outline
of a crown is the outline of its polygons, since `world.frag` is drawn without `discard` and a fragment
shader can't draw past the edge of a face.

## What it costs

Measured on the M4 Pro at 2560x1440 in a street of the village at night with 100 characters in it, as GPU
time per frame over 16 rounds, the print took 8.8 ms with everything on and 6.2 ms with the parts of
Quality off. The largest single part is the match of a color against eight inks, which depends on the color
of a corner alone and can move to the vertex shaders.

## Checks

Tests check what the light and the shade are at noon, under a ceiling of cloud and under a moon, that the
fog of a land with inks fades to its paper, and that low and high quality draw different frames
(`client/render/style_test.cc`). `client/ui/settings_test.cc` checks that a settings file from before
Quality still loads. `client/render/triangles_test.cc` checks what a corner packs and which faces round
together.
