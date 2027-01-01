# Sky and weather

The servers keep the time of day and the weather of a land, and the client draws both.

## The sky

The sky is a ball around the camera, drawn first (`client/scenery/sky.h`), from the land's `sky` colour at
the horizon, which the fog fades into, to its `zenith`. The sun is a disc brighter than white with a
glow, spread by the bloom. The `day` sky of a land's biome in the [world file](world.md#biomes) sets
them (`AtmosphereOf`, `client/scenery/atmosphere.h`), with a white sun over the Meadows, a big red one
low in the Ashlands' smoke and a pale moon over the Crypt.

- The sun and the moon are flat discs as wide as the sky's `disc_across` overhead, with a soft glow
  round them, which `sky.frag` swells as they near the horizon, to twice their size (the biome's
  `discs.swell`), while their colour turns to the one the biome gives them low down (`sun_low`,
  `moon_low`), orange and red by default. Their height above the horizon sets both, from the light
  `Paint` (`client/scenery/daylight.h`) places by the time of day.
- At sunrise and sunset the sky round the sun takes its low colour in a wide glow along the horizon,
  as strong as the biome's `sky_glow`, and a band of rose stands over the horizon on the other side.
  Clouds and the ceiling of bad weather are lit from below then (`under`), while lava lights the
  Ashlands' smoke from below at all hours, from the biome's `glow.under`.
- The stars turn over the night, with the moon, round a pole 30° over the horizon. `sky.frag` turns the way the camera looks
  before it cuts the sky into the stars' cells, and draws the milky way as a band of smooth noise with
  darker lanes through it, on the same turning sky.
- A biome with an `aurora` gets curtains of light in the sky while the stars are out.
  The shader steps through 9 heights of a sheet folded by noise, which it does for the pixels of the
  sky alone, and colors them from the biome's `low` to its `high`.
- A rainbow stands opposite the sun after rain, once the rain has stopped and while the ground is wet,
  with a fainter one outside it whose colors run the other way. `Rainbow` in
  `client/scenery/daylight.h` fades it in with the sun between about 2° and 40° up, since the bow is
  under the horizon with the sun higher than 42°.
- The sun has a core brighter than its edge, a soft ring just past it and, where the biome gives it
  `rays`, rays that turn slowly round it, all of which the bloom spreads. The Ashlands' sun has no
  rays and swells to 2.4 times its size as it sinks into a deep red.
- The moon is drawn as a ball lit from the side its phase says, with darker patches on its face from
  smooth noise, as dark as the biome's `patches`, and the side away from the light faint against the
  sky. The phase goes round in eight nights of the 40-minute day by the wall clock (`MoonPhase`),
  turning at noon, which keeps one moon through a night, and stops short of a new moon. The Crypt's
  disc is the moon at all hours (`discs.moon`).
- The light shafts start from where the sun or the moon is on screen ([Post-processing](shaders.md#post-processing)).

- All clouds are cumulus of one kind, a mound of stacked round lobes over a flat foot in two flat tones
  without ink lines ([One kind of cloud](#one-kind-of-cloud)).
- The clouds over the land are placed from the land seed, at 80
  to 130 m or 22 m over the highest floating island. The
  wind moves them at 2.5 m/s through a 900 m square around the camera, and a cloud leaving it fades
  into the horizon and wraps to the other side. `cloudiness` sets how many of a land's 40 are out,
  changed by the time of day and weather (see [The weather](#the-weather)).
- In bad weather a ceiling of cloud closes over the sky (`overcast`), all of it in rain, a storm or
  ash, and with gaps in cloudy weather. The sky shader draws it as a grid of triangles with heights
  from smooth noise, lit face by face, dark where the cloud hangs low. The clouds on their own go
  into it as it closes.
- Cloud shadows drift over the land. A cloud shades it by five disks along its length (`CumulusShade`).
  Once per frame `Sky::CastShade` draws the shade of the 64 disks
  nearest the camera target into a picture of 128 pixels square over 400 m of land (`Plan`,
  `client/render/plan.h`), by where the way to the sun would meet the sea's level. The world shader
  follows the way to the sun down to that level and reads the picture once. Going through all 64 disks for
  each pixel would take over a third of a frame. A clear day skips both.
- The sea and the clouds run on the renderer's clock, advanced by `Animate`, which a film can slow
  (see [Cinema](cinema.md)).

### One kind of cloud

| Clouds | Drawn by | Height as a share of the length |
|---|---|---|
| Two banks along the horizon | `FlatBank` in `client/shaders/flat.glsl`, in the sky shader | About 0.5 |
| Over the land, up to 40 | `Sky`, which shares eight models between them, 55 to 120 m long | 0.4 |
| Low over the sea, for the view from above | `LowClouds`, nine models of 45 to 105 m | 0.22 |

A cloud of the banks is up to about 45° wide, where a bare disc would show as a circle. `FlatBillow` moves the outline
and the edge of the shade by up to 0.034 radians, with lumps of 4.3° and 1.7° from a cellular noise that repeats
round the horizon.

`FlatCumulus` in `flat.glsl` gives the light and the shaded tone to all three. `CumulusLobes`
(`client/scenery/cumulus.h`) places the balls of a model from a seed, in three rows with towers between low
ones, and `CumulusMesh` keeps the faces on the outside, about 3,500 triangles. The normals lean from those of
a ball to those of the whole cloud, which gathers the shade into one mass, and the lower a cloud is below the
camera, the more of it is in the shade. The light from below at sunset and over lava goes on the shaded side.

![Before, faceted clouds with ink lines hung in front of the round ones on the horizon. After, all of them are round, with a flat foot and a rose shade](screens/clouds.webp)

## Day and night

The server sends the time of day with the world (`World.sky`, see
[decision 0037](decisions/0037-the-server-owns-the-sky.md)), where 0 is midnight, 0.25 sunrise, 0.5
noon and 0.75 sunset, and a day lasts 40 minutes. `AtmosphereUnder` (`client/scenery/daylight.h`) works out
the atmosphere from it each frame.

- A land's own look is its day. A biome with a `dawn`, `dusk` and `night`, as the Meadows, the
  Ashlands and Campus Martius have, blends night to dawn to day between 0.18 and 0.33 and day to
  dusk to night between 0.67 and 0.82, across all colours, the fog, the sun disc and the clouds.
- The sun rises in the east, stands 55° high in the south at noon and sets in the west (`SunAt`). While
  it's down the moon lights the land from the opposite side of the sky, with a pale disc. Both lights fade out
  at the horizon, which hides the switch.
- A sun or a moon under 27° lights the land from 27° up on the same way across the ground
  (`light_from` in the `Atmosphere`), as its shadows are cast ([Post-processing](shaders.md#post-processing)).
  Flat ground would otherwise get next to no light at dawn and dusk, with long shadows that hardly
  show in it. The disc, the glow round it, the rim of light and the glitter on water stay with the real
  sun.
- The night is blue and bright enough to tell a figure's colors by. In the Meadows the moon's light is a
  third stronger than the shade's, which keeps the woods from going black under it, and the fires and windows
  bring back the warm colors round them.
- At night stars come out on the sky ball, a few per cell of the sky seen from below, bright enough
  to bloom, twinkling at their own phases. Weather that covers the sky hides them.
- The Crypt is under the ground and has no sky ([Dungeons](dungeons.md#on-screen)).
- The windows, lanterns and arrow slits of a town's buildings burn at the `lamps` of the
  day's sky, 45%, and light up in full from dusk to dawn ([Buildings](buildings.md#buildings)).
- Day and night, in the Graphics settings, turns it off, fixing the land at its day.

## The weather

The server also sends the weather's kind, its strength (0 to 1 as it comes and goes) and the wind.
The server ramps its own spells up and down in strength over 90 s, while a game master's
`/weather` sets one at once, and the client eases both across over 8 s with `SkyBlend`
(`client/scenery/weather.h`). It keeps the weather it shows apart from the one it was sent, and the
going weather's clouds, fog and light fade into the coming one's over the whole ease, while what
falls from the old one thins out over the first half before the new one starts in the second, which
keeps rain from turning into snow in a single frame. Rain into a storm, and weather into or out of a
clear sky, fade straight across, and the wind eases towards the one sent. `Weather`
(`client/scenery/weather.h`) draws what falls and glows, after the sea.

`Overcast` in `client/scenery/daylight.cc` changes the light with the weather, by its strength.

| Weather | Sky and fog | Light on the land |
|---|---|---|
| Cloudy | More clouds, with a ceiling half closed | The sun loses 30%, and the shadows about half of their depth |
| Rain | Gray, with the fog 38% nearer | The sun loses 55%, shadows fade to a sixth, colors turn duller and bluer, and the lamps and windows burn as on a clear day |
| Storm | Darker, with the fog at half its distance | The sun loses 75%, colors turn duller and darker once more, and the lamps burn at 80% |
| Mist | Pale and close, over the low sky as well (`veil` in `sky.frag`) | The sun loses 40%, and shadows fade to a sixth |
| Ash | Brown | The sun loses 40%, and shadows fade to a sixth |
| Fire | Red | The light turns red |

Shadows fade because clouds spread the light of the sun over the whole sky. The clouds that are still out under a
closing ceiling take its gray (`FlatCumulus` in `flat.glsl`). [Light and shade](art-styles.md#light-and-shade)
has the numbers of the shaders. Fireflies go by the hour alone (`Atmosphere::darkness`), and stay away from a
storm at noon.

- Drops, flakes and embers are computed from the clock alone, falling from the top of a box around
  the camera to the ground, with their landing place per round from a hash of their number and the
  round. Frames keep no state, and the box follows the camera by wrapping.
- Rain falls at 10 m/s as wind-slanted streaks, leaving rings where drops land, wider on water.
  Above 40 m, or the biome's `snow_from`, where the ground is white, it falls as slow, swaying snow.
- In a biome with a `winter` all rain falls as snow, over water and on sky islands too. The ground stays
  dry, storms have neither lightning nor thunder, and wind takes the place of the sound of rain.
  `world.frag` turns leaves white where they face up, with an uneven edge, and `plants.vert` dusts the
  tips of the plants. The data of the lands leaves `winter` out, and the example below snows on the Meadows.
- In a land with inks a drop is cut as a thin line of 1.5 m, two in the key ink for one in the color of
  the paper, which shows on dark ground and on light. A land without inks has a shorter streak of flat
  color, with ten drops drawn for seven of the print (`RainStrokes`, `client/scenery/weather.h`).
- Rain soaks the ground over about a minute and the sun dries it over about three. The world shader
  darkens wet upward faces and adds a specular highlight.
- Puddles gather on wet, flat ground, in hollows and in patches of noise that the
  [ground map](shaders.md#post-processing) holds, larger the wetter it is, and stay for a while after the rain.
  They mirror the color of the sky the reflected way, the light of the fires and windows near them and
  the sun, while rings spread on them where drops land.
- A storm throws lightning, more often the stronger it is, mostly ahead of the camera, as a jagged
  blooming line with a fork, flickering. For as long as it lasts the land is brighter
  (`Renderer::Strike`), and the clouds light up from within round it. The flash falls on the land evenly
  and the shadows stay where the sun puts them, since a light that moves for a tenth of a second would
  redraw each shade twice.
- The Ashlands get ash (grey tumbling flakes) and fire (trailing embers that burst into sparks and
  spread a ring of light on lava).
- Glows are round additive lights fading to zero at the edge. Sparks rise off the Ashlands'
  lava, more at night. They sit in ground cells around the camera, placed by a hash of the cell, which
  keeps them fixed as the camera moves.
- Motes drift in the air round the camera in all weathers, from the biome's `motes` in the
  [world file](world.md#biomes), as pollen in the Meadows, sparks rising off the Ashlands, dust in the
  Crypt and blue sparks over Campus Martius. They fill a box 26 m wide a little ahead of the camera,
  up to 6 m over the ground, placed by a hash of their number and moved by the wind and the clock, and
  they fade in at the box's sides and where they come round at its top and bottom. Each is a round
  additive glow, as bright as its own `glow` and the light it catches (`shine`), which twinkles as it
  turns, and rain and storms wash out up to 85% of them.
- At night the motes of a biome with `night_colors` give way to fireflies one after the other as it gets
  dark. They fly lower, are dark for about a quarter of the time as they blink, and light the ground within 2.6 m of them.
- Weather, in the Graphics settings, turns it and its sounds off, while the flakes of a body
  crumbling away and the motes still show ([Crumbling away](figures.md#crumbling-away)).

```protobuf
winter { snow: 0xEEF0F5FF crowns: 0.55 day_paper: [0.91, 0.95, 1] dusk_paper: [0.92, 0.89, 0.96] }
```

![The Meadows in winter, with snow on the ground and the trees, and falling on the square of Kindlewick](screens/winter.webp)

## Fireworks

`Fireworks` (`client/scenery/fireworks.h`) draws shells that climb, burst and burn out, from the kinds
in `data/fireworks.txtpb`. `Renderer::fireworks().Launch` takes a `Rocket` with a kind, the place of the
launch and of the burst, a size and a seed. The [shows](#shows-over-the-lands) and the
[cinema tool](cinema.md#shots) launch them.

<!-- diagram: fireworks -->

![Fireworks over the clock tower of Kindlewick at midnight, with a violet ring, a golden palm and a blue ball above the snowy roofs](screens/fireworks.webp)

A kind has a radius, the seconds of its climb and one or more layers of stars.

| Shape | Directions of the stars |
|---|---|
| `BALL` | all ways, on a spiral over a sphere with a turn by the golden angle between two stars |
| `RING` | a tilted circle |
| `PALM` | the upper part of the sphere, for a dozen thick limbs |
| `DRAWING` | the points of `lines`, evenly spaced along them, which makes the heart, the star and the digits of a year |

The place of a star is a function of its age $t$ (`StarAt`, `client/scenery/fireworks.cc`), which lets a render start at a
chosen moment. The air slows it by $k$ = 2.6 per second (`kDrag`). With $\mathbf{w}$ for its whole way from the burst and $s$
for the layer's `sinks` in m/s, its place seen from the burst is $\mathbf{p}$.

$$
\mathbf{p}(t) = \left( 1 - e^{-kt} \right) \mathbf{w} - s \left( t - \frac{1 - e^{-kt}}{k} \right) \hat{\mathbf{y}}
$$

A star has gone half of its way after $\ln 2 / k$ = 0.27 s and 93% after a second, and its fall tends to $s$.

- The picture of a star is a stroke along the last `tail` seconds of the path, thin at the old end and round at the
  head, in two flat tones with the lighter one inside. The stroke turns from white to `color` and halfway
  through to `turns`, and shrinks as the star burns out. Far away it keeps a width of 0.0036 radians, about
  four pixels at 1080p.
- `glints` are sparkles with four points in two flat tones, late in the life of a star and up to 1.3 s
  after. The crackle has four per star.
- The burst starts with a spiked flash of 0.16 s in two tones.
- The four brightest bursts cast a pool of light on the ground through the [light map](buildings.md#lamplight), 6 m
  over the ground under them, with a reach of the height plus 1.4 times the radius. The sky, the
  clouds and the ambient light brighten by the distance to the camera's look point, with half the
  light at 90 m, and level off for many bursts at once.
- The water shows them in its reflections. Fog starts three times as far from them as from the land.
- A file is refused with more than 240 stars in a kind, which bounds a kind to about 9,000 triangles.
- Their sounds are on the page about [sound](sound.md#fireworks).

### Shows over the lands

A `shows` entry in `data/fireworks.txtpb` launches volleys over a land from 31 December to 6 January, by
the date in UTC. `ShellsOf` (`client/scenery/firework_shows.h`) derives the shells from the entry and the
wall clock alone, which shows all players the same ones without a message from the server.

![The digits 2027 in golden sparks over the clock tower of Kindlewick at night, seen from the square with the fountain](screens/firework-show.webp)

| | Kindlewick | Campus Martius |
|---|---|---|
| When | at night, with `Darkness` over 0.6 | at all hours, since its sky is dark |
| A show | 45 s in 150 s | 45 s in 120 s |
| Shells | 2 per 1.8 s | 3 per 1.8 s |
| Finale | the digits of the year in the middle, two willows and a peony | two willows and a palm |
| Middle | 95 m north of the town, behind the clock tower as seen from the square | the middle of the land |
| Bursts | up to 36 m from there, 40 to 60 m up | 15 to 105 m from there, 36 to 50 m up |

- A client that enters a land, or whose picture stopped for over a second, starts with the next volley.
- The digits face the camera of each player.
- With the lightning turned off in the settings, or with less motion, the bursts don't light up the sky and
  the land around the player.
