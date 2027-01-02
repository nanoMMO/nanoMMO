# Design guide

The look, the sound and the feel that the parts of nanoMMO share, for whoever adds a land, a monster, an item, a skill
or a window. Each part links to the page that says how it works.

## Direction

nanoMMO is an adventure in the style of a Japanese role-playing game, in a world that is a little dark and keeps some
secrets. It is drawn as a woodblock print, and code makes the shapes from numbers in the repository
([Drawn from code](graphics.md#drawn-from-code)).

| Aim | What it means for a change |
|---|---|
| Drawn by a hand | Flat color in the light or the shade, ink lines, and strokes with thick and thin ends. No surface has a gloss like plastic |
| Darker, and still in color | Noon is dim enough for a lit window to stand out. Shade is blue, violet or slate, and black is kept for ink |
| Mysterious | Mist, pools of sun and lamps show a part of a place and leave the rest to walk to |
| Heroes stay readable | A player finds friends, enemies and the target within a glance, in a crowd and at night |
| Used | Clothes, blades, walls and streets show wear, and two of a kind differ |
| One world | Lands differ in plants, stone, weather and colors, and share the way they are drawn |

## What the eye finds first

Brightness and strong color are limited, and go to what a player has to see. A new thing takes a place in this order
and stays below the row above it.

| Order | What | How it stands out |
|---|---|---|
| 1 | Skills, hits and what is about to hit you | Light, motion and the strongest colors, for under a second |
| 2 | Your character, your target, players of other factions | Clean outline, a light side also in the shade, faction color |
| 3 | Monsters, NPCs, loot, quest scrolls | Outline and a color apart from the ground |
| 4 | Fires, lamps, windows, gates | They glow, and light what is near them |
| 5 | The ground, buildings and plants near you | Inks of the land, with wear and variation |
| 6 | The far land | One tone per layer, in the fog |

| Limit | Value | Where it is |
|---|---|---|
| Brightness of a figure | 0.5 to 2 times the picture around it, at noon and at night | `figure_light` of the biome, checked by `FiguresKeepToTheLightOfTheirLand` |
| Light side of a figure in a shadow | 50% of the way from the shade to the light | `kFigureInShade`, `client/shaders/flat.glsl` |
| Lamps and windows by day | 45% of their light at night | `lamps` of the sky in `data/world.txtpb` |
| Pull of the inks | 85% on the land, 22% on figures | `inks` and `figure_inks`, `client/render/style.h` |
| Creatures | Up to 86% of white | `kMostMatte`, `client/shaders/flat.glsl` |
| Lines | Full up close, 40% by 45 m, gone by 90 m | [Lines](art-styles.md#lines) |

Outlines of figures have no edge of light. It looks like a sticker on a dark land.

## Colors of the lands

A land has one mood, one thing that lights it and one accent. The pictures are drawn from `data/world.txtpb`.

| Land | Mood | Lit by | Accent |
|---|---|---|---|
| [Meadows](island.md) | A walled town between hills, homely and a little uneasy | Pools of sun between clouds, windows and lanterns | Rust red by day, lamp yellow by night |
| Ashlands | Dunes and ash under smoke | A low red sun and the lava | Ember orange |
| [Crypt](dungeons.md) | Halls and graves of gray stone, where it is always night | Torches, candles and an aurora | Pale green |
| [Campus Martius](factions.md) | Black rock under a cold sky, made for a battle | Moonlight, fires and the crystals of the towers | The colors of the three factions |
| [Candlemere](castles.md) | A castle in green highlands | A dim sun, candles and stained glass | Candle gold |

![The ground, the sky and the inks of the Meadows by day, at dusk and by night](screens/palette/meadows.svg)

![The ground and the sky of the Ashlands](screens/palette/ashlands.svg)

![The ground and the sky of the Crypt, which has one sky at all hours](screens/palette/crypt.svg)

![The ground and the sky of Campus Martius](screens/palette/campus-martius.svg)

![The ground and the sky of Candlemere](screens/palette/candlemere.svg)

- `hues` are the colors that a surface of the land is matched to, and `inks` what it is printed in at that hour
  ([A woodblock print](art-styles.md#a-woodblock-print)). A model is painted in the bright hue, and the hour darkens it.
- A color for a new model starts from the ground or the hues of the land. A color outside of them is the accent of the
  model, on a small part of it.
- After a change to a color in `data/` or in the headers of the interface, `python3 scripts/palette.py update` draws the
  pictures again. The lint stage checks that they are current.

## Factions

![The blue of Concordia, the yellow of Fortuna and the red of Victoria](screens/palette/factions.svg)

The color of a [faction](factions.md) is on the cloth, the flags, the crystals and the names of the players. Other
clothes, monsters and buildings in Campus Martius stay clear of the three. A faction also has an emblem, which is an
olive branch, a wheel or a laurel, since a color alone doesn't reach a player who sees two of them alike
([Accessibility](accessibility.md)).

## The interface

![The colors of the interface, for wood and paper, accents, names and numbers](screens/palette/interface.svg)

- Windows are charred wood with words in bone, cut by hand and slightly uneven. Maps are cream paper.
- Mustard marks one thing at a time, which is the tab in front, the item picked or the bar that fills.
- Red is for health, damage and what is hostile. The main button of a window has it too.
- Announcements come in at the top left, in chalk on dark smoke, and leave the middle of the screen to the game.
- Text on wood keeps the contrast in `client/ui/looks/contrast_test.cc`, and a pair of colors that tells things apart
  has to pass `client/ui/looks/palette_test.cc` in all three color sets.

[The interface](interface.md#the-interface) has the fonts and the sizes.

## Materials

A material has one way to be drawn, which all lands use with other colors and numbers. Two ways to draw stone next to
each other look like two games.

| Material | Use | Differs by land in |
|---|---|---|
| Paving | `LayCobbles`, `client/scenery/paving.h` | Size, color, moss and wear |
| Walls of cut stone | `AddStones`, `client/scenery/castle/masonry.h` | Height of the courses, color, mortar |
| Columns and pillars | `AddShaft`, `client/scenery/castle/masonry.h` | Girth, flutes, color |
| Water, falls and fountains | `PrintStrokes`, `client/shaders/print.glsl` | Speed, width of the strokes, inks |
| Trees | `GrowTree` and `AddFir`, `client/scenery/trees.h`, `firs.h` | Species, bark, crown |
| Climbing plants | `GrowCreepers`, `client/scenery/creepers.h` | Leaf, density |
| Dust and stones that a blow throws up | `DustOn` and `StoneOn`, `client/scenery/ground.h` | Taken from the ground at the place |
| Clothes, armor, weapons, hide and bone | `wear.glsl`, by the `surface` of a part | [Wear](figures.md#wear) |

- A second state of a material, such as faster water or wet stone, is a number of the same drawing. A blend of two
  drawings shows a seam.
- Shapes are a little off. Stones have broken corners, posts lean, and a row has uneven gaps. A perfect circle, a
  straight edge of many meters or a regular grid looks like a placeholder, apart from
  [corrupted ground](scenery.md#corruption), which is square on purpose.
- A color changes over a few meters of a surface and between neighbors of a kind, in turf, paths, trunks, roofs, cloth
  and blades. One tone over a whole wall is flat, and noise per triangle looks like cut glass.
- Plants lean a little in the wind and beside a player. They stay where they are drawn, and come into view by growing.

## Figures

| Part | How it is |
|---|---|
| Person | About 1.9 m, a little over six heads tall, with long legs |
| Face | A narrow jaw, a flat chin, and eyes of one flat shape |
| Hands | Flat sides, four fingers as one, and a thumb |
| Hair | Locks laid over one another, matte |
| Clothes | Dark, grayed dyes in layers of cloth, leather and steel, with one part in a strong color |
| Movement | 12 poses a second ([Held poses](figures.md#held-poses)), feet planted through an attack |
| At rest | One calm pose with weight on both feet |
| Animals | They attack with their feet, their jaws or their horns, and step into the blow |

A monster reads by the outline. It has one feature that no other creature has, such as the tusks of the Woolly Mammoth,
and the size says how dangerous it is.

## Skills and hits

- A skill is one idea that a person could draw with a pencil ([Skill art](figures.md#skill-art)), such as a flake of
  snow or a torn sky. Rings of light around the player and columns of sparks are left out, since they fit all skills
  and tell none of them apart.
- The wind-up shows on the body of the attacker, and the landing as a wave, dust or broken ground. The ground carries
  no markers of where a blow will land.
- What breaks out of the ground has the color of that ground.
- A heavier blow holds both sides still for longer, throws more light and shakes the camera more. Strike, which lands
  about once a second, stays below the times that throw [rays](figures.md#rays).

| Feedback | Player who strikes | Who is struck |
|---|---|---|
| Body | Held for the skill's `stop_ms` | Tips back. A player also turns pale and then red, up to 0.36 s after the blow |
| Number | White, or larger and orange for a [critical hit](combat.md) | Red |
| Sound | On top of the mix, with other sounds 6 dB down for 70 ms | A thud, with a layer for bone, plate or stone ([Hits on hard materials](sound.md#hits-on-hard-materials)) |

## Sound

- A sound comes from the place of something in the world, and gets quieter and duller with the distance.
- Effects are made by code or were made for the game with open models ([Sound effects](sound.md#sound-effects)). They
  are short, dry and low. A chime or a whoosh on a menu, a drop or a camera move is left out.
- The song of a land steps back for a musician whom the player walks up to ([Ducking](sound.md#ducking)).
- Your hits come before all other sounds when voices run out ([The mix](sound.md#the-mix)).

## Before a pull request

| Change | Look at it |
|---|---|
| All | In motion, from close up and from 30 m away, at noon and at night |
| A land | Beside the Meadows, with a player in each faction's uniform in it |
| A building or a prop | Beside a player, for the size, and from behind |
| A monster | As an outline in the fog, walking, attacking, struck and dead |
| Clothes or a weapon | On two builds, from the front and the back, in the Crypt and in the Meadows |
| A skill | With six players who use it at once, on grass, on stone and on snow |
| A window | At 1280 by 720, with large text, with More contrast, and in Romanian, whose words are longer |
| A sound | In a fight with ten others, and alone at night |

`--view`, `--watch` and `nanommo_cinema` show most of these without a server
([The content viewer](content.md#the-content-viewer), [Without a window](headless.md)). What it may cost is on
[A frame of the client](frame.md#crowds).
