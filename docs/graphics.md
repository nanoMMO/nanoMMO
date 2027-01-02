# Graphics

The client draws the game with raylib and OpenGL 3.3, or WebGL 2 in a browser, from shapes that it builds in
code. These pages have the parts.

| Page | What's in it |
|---|---|
| [Design guide](design.md) | The direction of the look, the palettes, and the limits for light and color |
| [A frame of the client](frame.md) | The order of a frame, crowds, and the window with the numbers of a frame |
| [Figures and moves](figures.md) | People, monsters, their weapons and cloaks, how they move, and the effects of skills |
| [Buildings and streets](buildings.md) | Towns, with their walls, houses, fountains, bridges and gates |
| [Grass, plants and islands](scenery.md) | What grows in the lands, corrupted ground, floating islands and birds |
| [Sky and weather](sky.md) | The sun, the moon and the clouds, the time of day, rain, storms and ash |
| [Art style](art-styles.md) | The woodblock print, with the light, the lines and the inks, and the quality in the settings |
| [Shaders](shaders.md) | The shader files, how they load, and what runs over the whole frame |

## Drawn from code

The aim is for code to drive the whole graphics pipeline, from the characters and their animations
to the buildings, the weapons and the rest of the game's assets, which come from maths and C++ in
the repository in place of models, textures or animations made in an editor and downloaded. A shape
is a handful of numbers in `data/`, such as a sword's blade length or a figure's limbs between the
joints of the rig, which the client turns into meshes as it loads. A change to how the game looks is
then a diff that's reviewed and tested like the rest of the code, while the desktop, browser and
phone clients draw the world from the same files.

| Part | Built by | From |
| --- | --- | --- |
| Characters, skeletons, their builds, hair and moves | `client/figures/rig.cc`, `figures.cc`, `hair.cc`, `moves.cc` | `data/rig.txtpb`, `data/figures.txtpb`, a monster's body in `data/monsters.txtpb` ([Figures and the rig](characters.md)) |
| Swords, flasks and bones | `client/figures/swords.cc` | An item's look in `data/items.txtpb` ([Swords](figures.md#swords)) |
| Polearms, axes, maces and staffs | `client/figures/weapons.cc` | An item's look in `data/items.txtpb` ([Weapons](figures.md#weapons)) |
| Spiders | `client/figures/spiders.cc` | Legs and balls placed in code ([Spiders](ai/spiders.md)) |
| Skill effects | `client/figures/fx.cc` | The skill's fx in `data/skills.txtpb` ([Fx](figures.md#fx)) |
| Terrain, with trees and rocks | `client/scenery/chunks.cc`, `trees.cc`, `firs.cc`, `foliage.cc`, `roots.cc`, `bark.cc`, `rocks.cc` | A land in `data/world.txtpb` ([The world file](world.md)) |
| Floating islands, their falls and the land seen from them | `client/scenery/sky_land.cc`, `falls.cc`, `far_land.cc`, `low_clouds.cc` | A land's `sky_islands` in `data/world.txtpb` ([Floating islands](scenery.md#floating-islands)) |
| Sea and fish | `client/scenery/sea.cc`, `fish.cc` | [Fish](island.md#fish) |
| Towers, gates, standards, the palisade, campfires and lobbies | `client/scenery/` | `data/world.txtpb`, `data/campus.txtpb` |
| A town's stone wall, buildings and streets | `client/scenery/stone_wall.cc`, `wall_line.cc`, `creepers.cc`, `buildings.cc`, `fountain.cc`, `spills.cc`, `automatons.cc`, `houses.cc`, `room_walls.cc`, `doors.cc`, `carpentry.cc`, `street.cc`, `paving.cc`, `lamplight.cc`, `shapes.cc` | A town in `data/world.txtpb` ([Buildings](buildings.md#buildings)) |
| Castles, with their rooms, stairs, furniture and gargoyles | `client/scenery/castle/` | A castle in `data/world.txtpb` ([Castles](castles.md#drawing)) |
| Sky, sun, moon, clouds and weather | `client/scenery/sky.cc`, `weather.cc` | [The sky](sky.md#the-sky), [The weather](sky.md#the-weather) |
| Fireworks | `client/scenery/fireworks.cc` | A kind in `data/fireworks.txtpb` ([Fireworks](sky.md#fireworks)) |
| The interface, the icons and the maps | `client/ui/`, `client/ui/looks/` | Paths cut in code and drawn through ImGui ([The interface](interface.md#the-interface)) |
| Pictures of items | `client/ui/item_previews.cc` | The item's model ([The picture of an item](items.md#its-picture)) |
| The logo | `scripts/logo.py`, into a picture the client ships | Cinzel Bold ([The logo](interface.md#the-logo)) |
| Hits, swings, designed skills and footsteps | `client/sound/soundboard.cc`, `mixer.cc`, `boom.cc`, `bones.cc`, `impacts.cc`, `swings.cc`, `strikes.cc`, `foley.cc` | [Sound effects](sound.md#sound-effects) |

The files that remain from outside the code are the interface's fonts (Grenze Gotisch, Commissioner,
Alegreya, Alegreya Sans and Noto Sans Thai, all under the SIL Open Font License), Font Awesome's icons,
which rlImGui carries, the game's [music](sound.md#music) and
[sounds of the skills](sound.md#the-recordings-of-the-skills), and Pixabay's recordings of
[the weather's sounds](sound.md#the-weathers-sounds).
