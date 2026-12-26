# The interface

The interface is drawn with ImGui in the theme of the game, from the loading screen and the login to the HUD,
the windows and the map.

What the interface shares between windows and keeps between frames, such as the fonts, the scale, the pictures
of items and the shapes it has cut, is in `UiState` (`client/ui/ui_state.h`). It belongs to the ImGui context,
which makes it with the first use and deletes it at the end, and a test that creates a context starts with a
fresh one. The keys, the mouse and the fingers are read once per frame into `Input` (`client/platform/input.h`),
which `App` owns and passes to the HUD and the windows.

## The loading screen

A loading screen (`client/render/loading.h`) covers the world from entry, plain dark with
[the logo](#the-logo) standing still in the middle and a tip at the bottom
(`client/ui/tips.h`). Before it, the login screen froze while connecting and gates built the new
land mid-frame.

- The cover fades in over 0.4 s (`Loading::kFade`), over the login screen or over the last picture of
  the land the player leaves.
- Entering a world and building a land each stall their frame, and wait until the cover hides
  everything. `Loading::covered()` turns true once a frame with the full cover is on screen, and the
  land is built in the next one.
- The cover stays up at least 2.1 s from when it went up (`Loading::kShortest`), however soon the land
  is built, which keeps it from flashing by. A land built later lifts it at once.
- The cover then fades out over 0.4 s as well while the fog lifts over 1.5 s (`kLift`), easing out,
  from two metres to the land's own distance, revealing the nearest things first. The renderer draws
  the atmosphere with the lifted fog (`Renderer::set_clear`) and leaves the land's setting alone.
- A long frame counts as 1/30 s, which stops the fade and fog jumping.
- A `Move` to another instance, in a handover or to and from Campus Martius, covers the world from
  when it arrives until the next instance has sent the player's world. The client connects on
  another thread (see [Logging in from the client](accounts.md#logging-in-from-the-client)),
  which leaves the frame free to draw the cover, and builds a land that differs behind it, as on
  entry. Until 0.118.22 it connected within the frame and kept drawing the world it was leaving
  until the next one came.
- What `Loading` does in a frame depends on the stage it is in (`Loading::Stage`), which goes from
  covering to covered and from there to lifting. An enum and a switch on it are what the
  [State](https://gameprogrammingpatterns.com/state.html) chapter of Game Programming Patterns starts
  from, before it gives each state a class.
- `Loading` is kept apart from raylib and ImGui, which lets its tests run without a window.
  `DrawLoadingScreen` draws on ImGui's foreground list, over the interface.

## The logo

The logo is the name in Cinzel Bold, white with a black edge, which reads over a bright land and a
dark sky alike. `scripts/logo.py` draws it from the outlines of the font, which is in `docs/theme/fonts`
since the client ships the picture alone, and needs skia-python. It
writes the picture that the client shows over the login and on the loading screen,
`client/assets/images/logo.png` (`DrawLogo` in `client/ui/logo.h`), and the one on the docs home,
`docs/assets/logo-letters.svg`.

- The edge lies outside the letters at 4% of their size, with mitered joins that keep its corners
  pointed. Where two letters stand close, their edges meet.
- The client's picture has letters 2000 pixels wide, sharp up to a 4K screen, and is drawn from
  mipmaps with trilinear filtering. `--hd` writes one 3200 pixels wide for videos, and `--plain` an
  SVG of the white letters alone, which the bar of the website has, since a black edge doesn't show
  on a dark page.
- The icon is the N of the logo with bolder strokes and an edge of 7%, which read at 16 pixels.
  `--icon` writes it for the docs, `docs/assets/logo.svg`, and for the web app,
  `web/public/favicon.ico`.
- Over the login the logo is as wide as the column under it, 400 points at most, and is left out where
  the window is too low for it. On the loading screen its letters take 46% of the width of the screen.

![The icon at 16, 32 and 200 pixels, on a light and on a dark tab](screens/icon.webp)

## The login scene

Behind the login screens is the Meadows in the evening, seen from the road outside its town
(`LoginScene` in `client/render/login_scene.h`). The land is the one that the player enters, drawn by
the world's own `Renderer` with the graphics settings of the game.

![Choosing who to play, with the last one already picked](screens/character.webp)

```
 window
 +----------------+------------------------------+
 |  logo          |                              |
 |                |         the town             |
 |  one column    |                              |
 |  for all the   |            characters,       |
 |  steps         |            one in front      |
 |                |                              |
 +----------------+------------------------------+
   LoginScreen       LoginScene
   (client/ui)       (client/render)
```

- `LoginStageOf` works out where the characters stand from the terrain, 24 m before the north gate,
  which `Terrain::WayIn` gives, on the road that leads to it. The clock tower is over the lane behind
  that gate. The place moves with the wall of the town when its size changes in `world.txtpb`.
- `LoginStage::CameraAt` has the camera between two places, one with the town in the picture and one
  close to the characters. It eases from the first to the second once the player picks or makes a
  character, and back after logging out, and drifts by up to 35 cm to the side. In a window that is
  taller than wide the characters are in the upper half.
- The one in front has a warm light (`PointLight::figures_alone`), which leaves the grass and the
  others in the dusk. Whatever they hold, they stand in one upright idle of `rig.txtpb`
  (`LoginScene::kPose`).
- The characters appear by dissolving in the way of [Crumbling away](figures.md#crumbling-away). The picked one
  walks to the front and trades places with the one there. A drag turns it, and an owner of a mount
  sits in its saddle.
- `LoginScreen` (`client/ui/login_screen.h`) has the steps, the lists and the text, and gives the
  scene a `LoginView` of them once a frame. The scene answers with where the characters are in the
  window (`LoginSpots`), where the screen takes the clicks on them.
- `Sounds::HearLogin` plays what the place sounds like in the game, such as the wind and the birds.
- The first frame has the form on a dark ground. The terrain and its models are built in the frame
  after it, and the scene then fades in over 1.2 s.
- `App::Settle` builds a terrain, unless the renderer has it already. A player who enters the Meadows
  arrives in the terrain of the login, and one who logs out from there sees the login over the terrain
  they left, which saves building it again.

## The interface

The interface is ImGui with custom shapes, drawn as if cut in wood. The land's name, the tabs and
the other headings are in Grenze Gotisch, and the rest is in Commissioner, whose FlairBold cut is for
large numbers. Letters they lack, such as Greek and Cyrillic ones, come from Alegreya Sans, which is
merged into each (see [Translations](translations.md)). The fonts are in `client/assets/fonts` with
their licenses, and the build copies them next to the client.

| Color | For |
|---|---|
| Ink | The dark behind a window's words, blocks under skills, and drawing on paper |
| Bone | Words and icons on ink |
| Cream | Paper, for the bag, the maps, a quest's picture and tooltips |
| Red | Health, damage and what's hostile |
| Mustard | The one accent, for the tab in front, experience, gold and an item picked |

- The scale is the window height over 1080 points, with a floor of three quarters, times the
  interface size (75 to 150 percent, on the Interface page). ImGui's padding, spacing and text follow
  it, with text rasterised at the drawn size, and our own drawing takes sizes in points through `Ui()`.

### The menu

`GameMenu` (`client/ui/game_menu.h`) is one menu over the whole screen, with seven tabs.

![The skills of a player, over the hotbar](screens/skills.webp)

| Tab | Key | What it shows |
|---|---|---|
| Character | C | Your character, whom a drag turns, with what you wear, what your bag has to wear, and what you're worth in a fight (`WorthOf`, by the server's own sums) |
| Skills | P | The skills in a grid by school, with the one picked in large. A press of a number, or a drag, puts it on the hotbar, which stays up under the tab |
| Quests | T | The quests you're on, with a picture for the one picked |
| Map | M, or Tab while held | The land from above |
| Crafting | K | The recipes, with what each takes and what you have of it |
| Party and guild | Y or G | Both lists beside each other, as both are about who you play with |
| Settings | O, or H for the help | The settings, the help, Log out and Quit |

- Escape opens the menu at the tab it was closed on, and closes it. The key of the tab in front closes
  it too, and another tab's key goes there. Q and E, or the arrows, turn the tabs and go round at the
  ends. W, A, S and D close it at once, since they walk.
- The world goes on behind it, darkened and blurred by `PostProcess::set_veil`. The HUD, the chat and
  the announcements wait while it's open, and the keys of the world are held back (`GiveKeysToMenu`).
- A blow leaves the menu open, as a weak creature would otherwise close a map you're reading or
  lose a name you're typing. It lifts the dark for 0.9 s, colors the sides of the screen red and shows how much
  health it took. Your health stays up for 4 s after it. Dying and the start of a trade close the menu.
- On the Graphics page the right third of the screen stays clear, which shows what a setting does.
- A tab comes in over 0.16 s and the menu over 0.18 s.

### Windows over the world

The bag, on I, is a separate window, from which items are dragged onto another slot, into a trade or
onto the ground. Talking, teachers, merchants, quest givers, heralds, trades, duels, the chat and the
events have windows over the world as well.

- `BeginPanel` draws a window on a dark slab, and `BeginSheet` on a sheet of paper. A window is dragged
  by its title. `looks::Reink` goes over the vertices of a window once it's built and turns the colors
  of `theme.h` into the inks of its ground, which covers ImGui's own widgets. What `AsDrawn` or
  `OnSheet` drew, such as a paper tile on a dark window, keeps its colors.
- A window over the world fades a little once left alone for 3 s (`kLeftAlone`), over 0.6 s, to 95
  percent. The mouse over a window, or something in it in use, such as a field being typed in, brings it back
  at once, and a window that opens starts whole. `FadeWhenLeftAlone` thins the alpha of each vertex
  the window and the windows inside it drew.
- A window wider or taller than the screen shrinks to it, and one left past an edge by a smaller
  screen or a larger interface size comes back inside (`KeepInside`, in `theme.cc`).
- A tooltip is on paper, 16 points right of the mouse and 10 below, times the interface scale, at 1.5
  times the least (`MouseCursorScale`), which keeps it clear of the pointer. ImGui's `ScaleAllSizes`
  rounds that multiple down, which under a scale of one put tooltips under the pointer.
- Text fields are a `TextBox` (`client/ui/text_box.h`), a rounded box with 18 points at the sides of the text
  and 12 over and under it, whose edge turns ochre while someone types in it. The chat and a small screen
  have less over and under the text.
- Escape closes one thing at a time, which is the menu, then the window of whoever you're talking to,
  then the bag. After that it drops the picked target, and then it opens the menu.

### The HUD

![The HUD in the square of Kindlewick, with the minimap, the quests and the events along the right edge](screens/hud.webp)

- Drops show the names of the items over them (`client/ui/drop_names.cc`), for the player's own within
  6 m and for the one under the mouse, up to eight. Names that would overlap move up, with a thin line
  down to their item.
- A click or a tap on a drop picks it up. F takes the drops in reach, unless a gate or a standing glass there
  takes the key.
- Your health is over the hotbar, with its number large at the left, and your experience is a thin line
  along the foot of the screen. The target is at the top middle, and a boss has a carved skull beside
  its bar, with marks where its phases change. The party's rows have the names, with a bar under those
  who are hurt. A phone shows up to four hoods with bars, in the colors of the members' cloaks.
- A thin chalk line under your health fills up over the cooldown of a dash and fades within a quarter of a
  second once it is full (`DrawDash` in `client/ui/looks/fight.cc`).
- The bars and the hotbar draw back while you're well, out of a fight and have no target (`looks::Stir`),
  and come up again at once.
- The end of a bar's fill runs out in splinters, and the health lost in the last moment is in bone.
- Names go to those the player asked for in the settings, then the party in mustard, then up to six
  others within 11 m, where there's room between the names and the HUD. The rest get a small mark. A
  hurt monster has a meter, and the target a red wedge. Heads behind the ground, a building or a tree
  lose theirs, which `Sight` tests against the land's shapes.
- Words over the world have a dark edge, and `looks::Dusk` lays still smoke behind the party, the chat, the
  quests, the events and the target, which keeps them readable over snow and grass at noon. It
  fills their box and fades out within 24 points of it.
  `client/shaders/smoke.frag` shapes and shades it as the smoke of the announcements, from noise that is
  worked out once into a texture of 256 pixels a side.
- The compass (`client/ui/compass.h`) shows in lands without a minimap, since the minimap has its marks,
  on the same smoke and with a larger N.
  It covers a quarter turn either side of the camera heading, with the picked monster, quest NPCs,
  gates and the walk target, and the distance to the one nearest the middle. Markers behind you wait
  at its ends.
- `LayOut` (`client/ui/layout.h`) places the pieces for the size of the screen, a phone's safe area and
  the interface scale. The top left stays free for announcements. On a computer, the smoke of the
  minimap, the quests and the events ends at the same distance from the right edge, and the slots of
  the hotbar are level with the foot of the events.
- Announcements (`client/ui/announcements.cc`) are written in chalk on dark smoke at the top left, which
  leaves the middle of the screen to the fight. They tell a land or a town on arriving, a town on
  walking in after at least 20 s outside (`TownGate::kAway`), a crossing likewise, a level, a finished quest and a new
  skill. One comes in over 0.9 s (`kComes`), stays for 3.2 s (`kHold`), or 1.3 s with another
  waiting (`kHoldBusy`), and blows away over 1.4 s (`kGoes`), after which the next one comes.
  - `client/shaders/chalk.frag` draws both the smoke and the words. The smoke is noise that drifts and
    that is bent by more noise, thickest behind the words, with slanted strokes where it thins out.
    The strokes keep to the screen and are drawn anew seven times a second, as a hand-drawn film is.
  - A letter is its outline, found where the font's texture falls off beside it, filled with two
    layers of strokes and thinned by a noise that stands for the tooth of a blackboard. A line runs
    across from the left at 620 points a second (`kHand`), behind which first the outlines and then
    the strokes appear.
  - ImGui draws the words as usual between two callbacks of its draw list, which turn the shader on
    and off. The smoke has the soot of the windows and the HUD, and the chalk their light lettering.
- A proclamation (`client/ui/proclamation.cc`) is a title across the screen in Grenze
  Gotisch, "Carpe diem" on dying, held while the player is dead. Its letters rise in 0.055 s apart
  (`kStagger`) over 0.5 s each (`kRise`) above a dark band. Once the letters are in, a gleam whitens
  them in a slanted band that crosses left to right in 1.1 s. It fades over 0.9 s (`kFade`) once the
  player is back.

### The mouse pointer

![Seven pointers in chalk with a dark edge, large on grass and at their size on sand, a dark window, corrupted ground and paper](screens/pointers.webp)

- The pointer says what a click would do. It is a sword over a monster, an arrow with a speech bubble over an
  NPC, a hand over an item, a gate, a terminal, a tab or a name in the chat, a beam in a text field, and
  arrows where something is dragged. `Cursor` (`client/render/cursor.h`) picks it once per frame.
- `DrawPointer` (`client/ui/looks/pointers.cc`) holds the shapes as paths in a box of 100 by 100, in the inks of
  the windows, and rasterizes one on the CPU with 16 samples per pixel. A dark edge goes around the shapes,
  which keeps them readable on snow and at night. A pointer is drawn when it is first shown, which takes a few
  milliseconds.
- The window system moves the picture, through `glfwCreateCursor` on a computer and the CSS `cursor` of the
  canvas in a browser, and it doesn't wait for a frame of the game. It is 32 points wide, with two pixels to a
  point on macOS and in a browser, and the scale of the screen elsewhere.
- GLFW draws a cursor on macOS at one pixel per point, and `tools/patches/raylib-cursor-points.patch`
  makes that two.

### How it's drawn

| Piece | File in `client/ui/looks` |
|---|---|
| Strokes that swell, knife-cut edges and hatching, from a seed | `hand.cc` |
| Blocks, meters, paper and carved words | `carve.cc` |
| Icons, drawn as paths | `icons.cc` |
| The grounds, and the ink that stands for each color of the theme | `grounds.cc` |
| The frame of a window, buttons and fields | `parts.cc` |
| Lines, levels, rows and words over the dark | `dark.cc` |
| Health, skills, target, party, the stick and a phone's buttons | `fight.cc` |
| Names over heads | `plates.cc`, `sight.cc` |
| The maps, and the texture they're printed on | `chart.cc`, `town_print.cc`, `castle_print.cc`, `woodblock.cc` |
| Item places, stories and tallies | `pages.cc` |
| The picture over a quest | `headpiece.cc` |


![Carpe diem across the screen after a death in the Ash](screens/carpe-diem.webp)

- An edge takes its cuts from a seed, which differs from one shape to the next and stays the same from
  frame to frame. A shape is cut once and kept as vertices, by kind, seed, size and color (`Stamped`),
  and moved to where it's drawn. Text is laid out per frame.
- The picture over a quest (`DrawScene`) is worked out from the quest, with its land, its monster, how
  many of them it asks for and its id as the seed.
- A skill's icon is one of the drawings in `icons.cc`, found by the Font Awesome code point of the
  skill's `icon`, or that glyph where there's no drawing for it.
- All fonts get the pixels per point of the screen at the start of a frame (`ShareDensity`). ImGui sets
  them on a font as it's pushed, while `ImDrawList::AddText` also takes a font that hasn't been pushed,
  whose letters would come out at one pixel per point, as on the left of the picture.
- `GuiRenderer` (`client/ui/gui_renderer.h`) uploads what ImGui laid out once per frame, in one vertex
  and one index buffer, then draws its commands from them. rlImGui, which still loads the fonts,
  sent off raylib's batch at each change of texture or clip instead, and an open bag changes texture
  once per item. Lists longer than 65,536 vertices work, since the renderer takes ImGui's `VtxOffset`,
  and what's between two callbacks goes through raylib's batch with the shader they put on.

![The name of an item on a Retina screen, at one pixel per point on the left and at two on the right](screens/font-density.webp)

## The map and the minimap

`CutLand` (`client/ui/looks/chart.cc`) draws a land's map once, as the land is built, from its terrain.
The coast, the hills, the trees and the roads are cut in ink on a texture of 6 pixels a meter for a land
512 m across, or 4 on a phone, and both maps lay that over a sheet of paper (`LandMap`,
`client/ui/map.h`). A town comes from its entry in the world file (`CutTown` in `town_print.cc`), with its
streets and squares as one shape, its wall as stakes or stones, and a small shape to a building, which goes
by the building's kind. Lamps, flags and props are left out. A bridge is drawn over the river with its
planks and rails, a little wider than it is (`CutBridges`).

A castle is on a second texture over the land's (`CutCastle` in `castle_print.cc`), at 6 pixels a
meter, and it comes from the floors, walls and roofs that players walk in
([Storeys](castles.md#storeys)). In the open it shows the roofs and the towers from the south. Under a
roof it shows the storey you're on, cut at 1.4 m over the floor, with its walls, doorways, stairs and
furniture (`LevelAt`). The map keeps the last five it cut. The maps then leave out the NPCs and
the monsters on other storeys, apart from your target and those with a quest, and a click on the Map walks
to the storey it shows.

Of the other players, the maps show the party alone (`ComradesOn`). A member in sight stands where the world
has them, and one further away where the server last said ([Parties](parties.md)), while the server sends
the place of nobody else at that distance.

| | Minimap | Map |
|---|---|---|
| Area | a square of 25, 45 or 80 m around you (plus, minus, wheel) | the whole land, which a drag moves and the wheel zooms |
| Gates, NPCs, quest marks, walk target, party, you | yes | yes |
| Monsters | the picked monster | those in sight |
| Names of the party | | yes |
| Names of the town, of a crossing and of the lands the gates lead to | | where they have room, and for the gates of a crossing once zoomed in |
| Past the edge | the picked monster and quests wait on the rim | |
| Up | north, or the camera heading (Interface page), with an N on the rim where north is | north |

![The minimap in Kindlewick, with the N on its rim](screens/minimap.webp)

- "Show the minimap" on the Interface page hides it, moving the quests up into the corner.
- A land whose entry in the world file says `minimap: false` hides both maps, as Campus Martius does in
  its lobbies and on its field, where they would give away the other side
  ([Lands and gates](world.md#lands-and-gates)). The Map tab says there that nobody has drawn a map of
  the land, the quests move up into the corner, and the compass comes up at the top. A phone's battle
  board takes the minimap's room this way (`LayOut`'s `mapped`).
- A double click on the minimap opens the Map tab, and a click on the map walks you there (see
  [Walking by yourself](worlds.md#walking-by-yourself)).
