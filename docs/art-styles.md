# Art styles

"Art style" in the graphics part of the menu's Settings tab picks how the world is drawn, and the
world changes with it while the menu is open, since the renderer takes the setting once per frame.
Woodblock print is the default. Original is the game as the other pages on [graphics](graphics.md) describe it, while the
others keep its shapes and change what the light does on them. The setting is `GraphicsSettings::style`,
the settings file keeps it by the style's key, and a key the client doesn't know loads as Original.

`world.frag` hands a style its inputs under `style != kOwn`, where the moon's dimming beside a lamp
and the shut-in share of a place are worked out a second time from the vertex and the ground map.
A term that the style shared with the game's own light made the shader compiler round that light
another way, which moved a value by 1 of 255 in a few pixels of Original. With the two apart,
Original matches a build without the styles in all values of five of the six views that were
compared. The sixth is a fight, where the cloth of one cloak differs between two runs of one build.

| Key | In the settings | What it draws |
|---|---|---|
| `original` | Original | The world as it was, pixel for pixel |
| `flat` | Flat color | A surface in two tones with a crisp edge between them, as a film drawn by hand has it |
| `inked` | Flat color with lines | The same, with fine lines along figures, buildings and trees |
| `painted` | Painted | A land with wear on its surfaces, stones lit at their edges and crowns in dabs of leaves, under a warm sun with wine in the shade, while figures stay in flat color with a clean line |
| `print` | Woodblock print | Flat color with lines, pulled to the few inks of the land, with the edge of a shade cut into strokes, a sky wiped down from the top of the picture and mist left as bare paper |

## What a style is

A style is a row of `Styles()` in `client/render/style.cc`, with numbers for its light, its shade,
its lines and its grade, and a `Surface` that names the functions of `client/shaders/style.glsl` that
draw the world for it.

- `Renderer::set_style` takes the setting, and `ShadeStyle` hands the row to the shaders of the
  ground, the figures, the grass, the undergrowth, the sea, the sky and the clouds as uniforms whose
  names start with `style`.
- These shaders pull in `style.glsl` and call its functions near their end, which give back what
  they were handed for Original. The table below has which shader calls what.
- A look's surfaces are in one file, which is `flat.glsl` for flat color, and the two flat
  styles share it.
- What a look does to the whole frame is in `finish.glsl`, which `combine.frag` calls as `Finished`
  after the bloom and the land's grade. `PostProcess` keeps the frame's depth as a texture while the
  style has a finish (`Style::finishes`), and as a render buffer for Original.
- The view for nerds ([The world as its wires](frame.md#the-world-as-its-wires)) works under each style. The
  wires alone look the same in all of them, since `Finished` leaves a pixel as it is where the wires
  stand alone, and follows the wave between the two.
- The character preview of the bag is lit by the style too, without the finish.
- The skills' strokes and pieces ([Moves and fx](figures.md#moves-and-fx)) keep their own shaders under each
  style.

| Shader | Calls | For |
|---|---|---|
| `world.frag` | `StyleFacing`, `Styled`, `StyledFog`, `StyledMark` | The normal to light by, the surface's color, the fog in layers, and the alpha that marks leaves for the lines |
| `grass.frag`, which `plants.vert` shares | `StyledGrass`, `StyledLog`, `StyledGrassMark` | A blade's or a plant's color, the bark of a log over it, and the alpha that keeps the lines off them |
| `sea.frag` | `StyledWater`, `StyledWaterMark` | The water's color, and the alpha that keeps folds off its waves |
| `spill.frag` | `PrintDice` and the inks | The strokes and rings of a fountain's water in the print style |
| `sky.frag` | `StyledSky` | The sky's steps and its banks of cumulus |
| `clouds.frag` | `StyledCloud` | A cloud over the land |
| `combine.frag` | `Finished` | The lines and the grade |

`world.frag` hands `Styled` three things it keeps on the way to its own lighting. `lamps` is the
light of the fires, the lamps and the glow of the surface, `aglow` is what a window, a bulb, a star
or an ember shines with, and the wet of the rain darkens the color.

A later look is a row in `Styles()`, a value of `Style::Surface` with its constant in `style.glsl`,
a file beside `flat.glsl`, a branch in the functions of `style.glsl` it draws differently,
and its name in the translations ([Translations](translations.md)).

## Light and shade

`LightOf` works out a style's light and its shade from the hour's atmosphere, which gives a land and
an hour their own pair of colors.

| Part | What it is |
|---|---|
| Light | `sun` of the sun's light, 80% for flat color, with what the sky gives a face turned up |
| Shade | `shade_depth` of the light, 70%, turned `shade_turn`, 42%, of the way to a violet (0.42, 0.36, 0.92) that takes `shade_sky`, 30%, of the color of the sky overhead |
| Under a ceiling of cloud | The shade closes on the light as the sun's share of the light falls from 45% to 10%, down to 30% of its depth and its turn, while `InkOf` takes 15% of the color and 20% of the brightness out of the inks |
| Under a moon | The light gives up `calm`, 50%, of its color and 15% of its brightness as it dims from 0.75 to 0.3, since a wall in full moonlight would glow blue |

## Rounded normals

The world is lit face by face, which a tone with a crisp edge would follow, one facet at a time. A
corner therefore carries a second normal and a second color in the mesh's second texture coordinates,
which Original leaves unread.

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
| Figures | Lit from the side, by a light that leans to the camera, which leaves about two thirds of a figure in the light and runs the shade down the side of a face. One read of the shadow map, 0.7 m toward the sun, says whether the figure stands in the sun, which keeps the shadows of its hair and limbs off it. A thin edge of light is on the sun's side and wider against the sun, and hair has a ragged band of light |
| Trees | A crown is in two tones of a fresher green, lit from the sky, with an edge clumped by noise. The shadow map's shadows fall from trees and stay off them |
| Grass | A blade is the color of its turf, which is the blades' own without what sets one blade from the next, and takes the tone of the ground's patch, which makes a meadow one mass. The tips of one blade in three are lighter, one in fourteen is drawn lighter along its length, and flowers keep their colors |
| Undergrowth | A plant is one mass in its own color, in the light or the shade by the corner, and what glows on it keeps the color it has |
| Water | 40% of the way to four flat steps of its light, with white dashes across the camera's view that hold for 0.4 s each, more of them where the sun comes off the water |
| Sky | The gradient in three steps, with two banks of cumulus along the horizon, white where the sun is on them and in one lavender tone elsewhere. A cloud is a mound of twelve stacks of discs with a flat foot, and its lit side is what its own shape leaves bare when moved from the sun |
| Clouds over the land | A ball in two tones |
| Fires and lamps | Their light goes on a surface as a pool of two flat steps, the outer one faint, at 0.06 and 0.4 of a white surface's light, and about twice as strong by night |
| Windows, bulbs, stars and embers | What they shine with stays as it is |
| Distance | Past 90 m a surface goes to one tone, and the fog comes on in six steps, which sets far hills and trees apart as flat layers |

## Lines

`inked` adds lines in `finish.glsl`, from the frame's depth and its alpha.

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

The print is flat color with lines and four more parts, in `print.glsl`. A land that has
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

A land without inks is drawn as the lined style with the cuts, the paper and the sky's clouds. The
Meadows have inks by day, at dusk and by night, and the other lands wait for theirs.

## A painted land

The painted style splits the picture in two. The land is painted, in `paint.glsl`, and figures keep
flat color's own shading with one hard shadow and a clean line round them. The paint is worked out
from the place in the world, which leaves it still when the camera moves.

| Part | How it's made |
|---|---|
| Wear | Two noises over the place in the world change how light a surface is and turn it warm or cool, with the finer one drawn out down a wall and fine enough on the ground to show inside a paving stone |
| Stones | A wall is in the light or out of it as a whole, by the normal of its face, and the rounded normal of a corner lightens the edge of a stone that leans to the sun and darkens the other |
| Foot of a wall | The share of the sky that a place is shut in from, which the village bakes at its corners and the ground's map has under trees and at the foot of what stands up, deepens and warms the color |
| Crowns | `PaintCrown` lays dabs of leaves across a face of a crown, each in one of three tones by where the light is, with gaps of deep shade among them, more of them where a face turns from the camera |
| Light | The sun is multiplied by `sun_tint`, of which a figure takes half, and the shade turns to wine (`shade`, `shade_turn`). What lies in shade is drawn a little over halfway to gray before the shade's color goes on, which lays a shadow in one color across stones of many |
| Ground | The ground turns from the light by its smooth normal and over a wider step than a wall, which leaves a rolling bank without facets |
| Cast shadows | The shadow map's own softness is kept at the edge |
| Sky | A deeper blue overhead, with the banks of cloud soft at the edge |
| Lines | A figure leaves 0.98 in the frame's alpha and takes a whole line. The land's line is brown (`line_color`), fine and broken, and is gone by twice `line_reach` |

The castle's shader hands a style the stones as `masonry.glsl` lays and lights them. A crown's
outline is still the outline of its polygons and it has gaps of shade where a painter would leave
holes, since `world.frag` is drawn without `discard` and a fragment shader can't draw past the edge
of a face.

## What a style costs

Measured on the M4 Pro at 2560x1440 in a street of the village at night with 100 characters in it,
as GPU time per frame over 16 rounds. The low settings ran on a quiet machine and are medians. The
full settings ran while other programs were drawing, which put the median of all five styles
between 10.0 and 11.0 ms, and the table has the least of the rounds for them.

| Style | Low settings | Over Original | Full settings | Over Original |
|---|---|---|---|---|
| Original | 3.5 ms | | 5.7 ms | |
| Flat color | 4.0 ms | 0.5 ms | 5.9 ms | 0.2 ms |
| Flat color with lines | 4.3 ms | 0.8 ms | 6.5 ms | 0.8 ms |
| Painted | 4.7 ms | 1.2 ms | 7.4 ms | 1.7 ms |
| Woodblock print | 6.2 ms | 2.7 ms | 8.8 ms | 3.1 ms |

Over five more runs of Original against Painted on full settings, Painted took between 1.2 and
1.7 ms more by the least of the rounds and between 0.5 and 0.9 ms more by the median. The largest
single part of the print is its match of a color against eight inks, which depends on a corner's
color alone and can move to the vertex shaders.

## Checks

Tests check that the settings keep a style by its key and take Original for a key they don't know
(`client/ui/settings_test.cc`), what the light and the shade are at noon, under a ceiling of cloud
and under a moon, that Original is the same frame once the other styles have been and gone, that
each style draws a different frame, that flat color lays more of the frame in runs of one color and
keeps its shade lighter than Original's, that the lines darken edges, and that the wires alone look
the same under each style (`client/render/style_test.cc`). `client/render/triangles_test.cc` checks
what a corner packs and which faces round together.
