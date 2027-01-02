# The interface

The interface is drawn with ImGui in the theme of the game, from the loading screen and the login to the HUD,
the windows and the map.

What the interface shares between windows and keeps between frames, such as the fonts, the scale, the pictures
of items and the shapes it has cut, is in `UiState` (`client/ui/ui_state.h`). It belongs to the ImGui context,
which makes it with the first use and deletes it at the end, and a test that creates a context starts with a
fresh one. The keys, the mouse, the fingers and the gamepads are read once per frame into `Input`
(`client/platform/input.h`), which `App` owns and passes to the HUD and the windows.

## The loading screen

A loading screen (`client/ui/loading.h`) covers the world from entry, plain dark with
[the logo](#the-logo) standing still in the middle and a tip at the bottom
(`client/ui/tips.h`). Before it, the login screen froze while connecting and gates built the new
land mid-frame.

- The cover fades in over 0.4 s (`Loading::kFade`), over the login screen or over the last picture of
  the land the player leaves.
- Entering a world and building a land each stall their frame, and wait until the cover hides
  everything. `Loading::covered()` turns true once a frame with the full cover is on screen, and the
  land is built in the next one.
- At the first start of the client the cover is up from the first frame (`CoverAtOnce`) and lifts on
  [the prologue](cinematics.md#the-prologue). An offline start has it from the first frame as well.
- The cover stays up at least 2.1 s from when it went up (`Loading::kShortest`), however soon the land
  is built, which keeps it from flashing by. The frame that builds the land counts in full, and a land that takes
  longer lifts the cover as soon as it's there.
- `Renderer::BuildLooks` builds the hairstyles and the creatures of the land behind the cover, which would each stall a
  frame of the game at their first sight, by up to 0.1 s on one core. `MonstersOf` and `NpcsOf`
  (`common/content/content.h`) list who lives in a land. This comes before the land, because the GPU process of a
  browser is busy with the shaders for the first second and the large meshes of a land would wait for it.
- The cover then fades out over 0.4 s as well while the fog lifts over 1.5 s (`kLift`), easing out,
  from two metres to the land's distance, revealing the nearest things first. The renderer draws
  the atmosphere with the lifted fog (`Renderer::set_clear`) and leaves the land's setting alone.
- A long frame moves the fade and the fog on by 1/30 s, which stops them jumping.
- A `Move` to another instance, in a handover or to and from Campus Martius, covers the world from
  when it arrives until the next instance has sent the player's world. The client connects on
  another thread (see [Logging in from the client](accounts.md#logging-in-from-the-client)),
  which leaves the frame free to draw the cover, and builds a land that differs behind it, as on
  entry.
- What `Loading` does in a frame depends on the stage it is in (`Loading::Stage`), which goes from
  covering to covered and from there to lifting. An enum and a switch on it are what the
  [State](https://gameprogrammingpatterns.com/state.html) chapter of Game Programming Patterns starts
  from, before it gives each state a class.
- `Loading` is kept apart from raylib and ImGui, which lets the tests run without a window.
  `DrawLoadingScreen` draws on ImGui's foreground list, over the interface.

## The logo

The logo is the name in Cinzel Bold, white with a black edge, which reads over a bright land and a
dark sky alike. `scripts/logo.py` draws it from the outlines of the font, which is in `docs/theme/fonts`
since the client ships the picture alone, and needs skia-python. It
writes the picture that the client shows over the login and on the loading screen,
`client/assets/images/logo.png` (`DrawLogo` in `client/ui/logo.h`), and the one on the docs home,
`docs/assets/logo-letters.svg`.

- The edge lies outside the letters at 4% of their size, with mitered joins that keep the corners
  pointed. Where two letters stand close, their edges meet.
- The client's picture has letters 2000 pixels wide, sharp up to a 4K screen, and is drawn from
  mipmaps with trilinear filtering. `--hd` writes one 3200 pixels wide for videos, and `--plain` an
  SVG of the white letters alone, which the bar of the website has, since a black edge doesn't show
  on a dark page.
- The icon is the N of the logo with bolder strokes and an edge of 7%, which read at 16 pixels.
  `--icon` writes it for the docs, `docs/assets/logo.svg`, and for the web app,
  `web/public/favicon.ico`.
- Over the login and on the loading screen the letters are in the middle of the window and take 46% of
  the width, or 84% over the login in a window that is taller than wide. A low window makes the logo
  over the login smaller, and leaves it out below a height of 22 points.

![The icon at 16, 32 and 200 pixels, on a light and on a dark tab](screens/icon.webp)

## The login screen

`LoginScreen` (`client/ui/login_screen.h`) has the account, the worlds, the characters and the making of one as
steps in a column of 420 points, which starts at 41% of the height of the window, or higher where a step
needs the room.

| File in `client/ui/` | Holds |
|---|---|
| `login_screen.{h,cc}` | The steps, the lists of the server and the requests to it |
| `login_form.{h,cc}` | The parts that the steps are built from, such as fields, the main button and rows of links |
| `character_looks.{h,cc}` | The presets and the rows for the looks of a new character |

![The login after a wrong password, with the error in a box between the logo and the form](screens/login-error.webp)

- An error is in a box over the form (`LoginScreen::BuildError`), which stays where it is, and the field
  that the error is about gets a red edge. Where the form reaches up to the logo, as in a low window,
  the box is to the right of the form.
- The links under the main button spread over the width of the column (`LinkRow`). Where they don't fit on
  one line they wrap from the left, 26 points apart.
- The version of the client is under the form, next to About. That opens the credits, with the page on
  GitHub, the contributors, the website and the chat. The names are in `client/ui/credits.cc`, and
  `client/ui/credits_test.cc` checks them against the list in `README.md`.

![The credits behind About on the login screen](screens/login-about.webp)

- Server and Graphics open under the links, one of them at a time, and Escape closes what's open.

## The login scene

Behind the login screens is the Meadows in the evening, seen from the road outside the town
(`LoginScene` in `client/render/login_scene.h`). The land is the one that the player enters, drawn by
the world's `Renderer` with the graphics settings of the game.

![Choosing who to play, with the last one already picked](screens/character.webp)

```
 window
 +----------------+------------------------------+
 |               the logo                        |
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
  that gate. The place moves with the wall when the size of the town changes in `world.txtpb`.
- `LoginStage::CameraAt` has the camera between two places, one with the town in the picture and one
  close to the characters. It eases from the first to the second once the player picks or makes a
  character, and back after logging out, and drifts by up to 35 cm to the side. In a window that is
  taller than wide the characters are in the upper half.
- The one in front has a warm light (`PointLight::figures_alone`), which leaves the grass and the
  others in the dusk. Whatever they hold, they stand at rest (`kAtRest`)
  and breathe.
- The characters appear by dissolving in the way of [Crumbling away](figures.md#crumbling-away). The picked one
  walks to the front and trades places with the one there. A drag turns it, and an owner of a mount
  sits in the saddle.
- `LoginScreen` (`client/ui/login_screen.h`) has the steps, the lists and the text, and gives the
  scene a `LoginView` of them once a frame. The scene answers with where the characters are in the
  window (`LoginSpots`), where the screen takes the clicks on them.
- `Sounds::HearLogin` plays what the place sounds like in the game, such as the wind and the birds.
- The first start of the client shows [the prologue](cinematics.md#the-prologue) over this land before the
  login.
- The first frame has the form on a dark ground. The terrain and the models on it are built in the frame
  after it, and the scene then fades in over 1.2 s.
- `App::Settle` builds a terrain, unless the renderer has it already. A player who enters the Meadows
  arrives in the terrain of the login, and one who logs out from there sees the login over the terrain
  they left, which saves building it again.

## The interface

The interface is ImGui with custom shapes, drawn as if cut in wood. The land's name, the tabs and
the other headings are in Grenze Gotisch, as are the names of items, skills and quests. What people say
and the stories of quests are in Alegreya, a serif, and the rest is in Commissioner, whose FlairBold cut
is for large numbers. The long lists of recipes and finished quests stay in Commissioner, which is easier
to scan. Letters a font lacks, such as Greek and Cyrillic ones, come from Alegreya Sans, and Thai ones
from Noto Sans Thai, which are both merged into it (see [Translations](translations.md#thai)). The fonts
are in `client/assets/fonts` with their licenses, and the build copies them next to the client.

| Color | For |
|---|---|
| Ink | The charred wood of the windows, the places for items, blocks under skills, and the lines of the maps |
| Bone | Words and icons on ink, and the line around an item's picture |
| Cream | The paper of the maps |
| Red | Health, damage, what's hostile, and the main button of a window |
| Mustard | The one accent, for the tab in front, experience, aurei and an item picked |
| Ember | The light under a skill that is ready |

- The scale is the window height over 1080 points, with a floor of three quarters, times the
  interface size (75 to 200 percent, on the Interface page), as long as 540 points of the height are
  left. ImGui's padding, spacing and text follow it, with text rasterised at the drawn size, and our
  drawing takes sizes in points through `Ui()`.

### The menu

`GameMenu` (`client/ui/game_menu.h`) is one menu over the whole screen, with a column of nine tabs at the
left.

![The column of tabs beside the map of the Meadows](screens/menu.webp)

![The skills of a player, over the hotbar](screens/skills.webp)

| Tab | Key | What it shows |
|---|---|---|
| Character | C | Your character, whom a drag turns, with what you wear, what your bag has to wear, and what you're worth in a fight (`WorthOf`, by the server's sums) |
| Skills | P | The skills in a grid by school, with the one picked in large. A press of a number, or a drag, puts it on the hotbar, which stays up under the tab with empty slots as hollows in the wood |
| Quests | T | The quests you're on, with a picture for the one picked, and those done, with their [cinematics](cinematics.md) to watch again |
| Map | M, or Tab while held | The land from above |
| Crafting | K | The recipes, with what each takes and what you have of it |
| Party | Y | The players of your [party](parties.md) with their levels and health, with a second column once the first is full, and a field to ask someone. Beside them are the [players nearby](#players-nearby) |
| Guild | G | The roster of your [guild](guilds.md) or the guild bank, what your rank can do, and the players nearby without a guild |
| Friends | L | Your [friends](friends.md), those who play first with the land they are in, a field to add someone, and the players nearby |
| Settings | O, or H for the help | The settings, the help, Log out and Quit |

- The column is as wide as the longest name (`StackTabs`), each with an icon. A screen that is too low for nine
  tabs makes them smaller. One that would leave the page less than 960 points, or 760 on a touch screen, has the
  icons alone, with the names in tooltips.
- Escape opens the menu at the tab it was closed on, and closes it. The key of the tab in front closes
  it too, and another tab's key goes there. Q and E, or the arrows, turn the tabs and go round at the
  ends. W, A, S and D close it at once, since they walk.
- Cmd or Ctrl with a number goes to that tab from the top (`PressedCommandNumber`). Both keys do it on all systems, also while a field is typed in. A number with one of them
  held leaves the hotbar alone. A page in a browser gets these keys in full screen, as they switch the browser
  tabs otherwise.
- It lies on the charred wood of the [other windows](#windows-over-the-world) (`GameMenu::DrawBoard`). The world
  goes on behind the wood, and the client leaves out drawing it (`GameMenu::covers`). The HUD, the chat and the
  announcements wait while it's open, and the keys of the world are held back (`GiveKeysToMenu`).
- A blow leaves the menu open, as a weak creature would otherwise close a map you're reading or
  lose a name you're typing. A cut of a brush crosses the screen under the page for 0.95 s, broader for a blow
  that takes a larger share of the health (`looks::DrawCut`), with the health it took at the foot. Your health stays up for 4 s after it. Dying and the start of a trade close the menu,
  which stays shut until you're back on your feet (`GameMenu::set_shut`), as the death screen is part of the
  HUD that waits under it.
- On the Graphics page the right third of the screen stays clear, which shows what a setting does.
- Full screen is on that page and among the graphics of the login screen, saved as `full_screen` (18) under
  `graphics` in `settings.txtpb`. F11 turns it on and off on a computer. `FullScreenSetting`
  (`client/platform/full_screen.h`) asks the window for a change and lets the setting follow a window that
  the system changed, or that refused for 3 s.

  | Where | Full screen is |
  |---|---|
  | macOS | A separate space, as by the green button |
  | Windows and Linux | A window without a frame over the monitor it was on |
  | A browser | The page over the display ([The client in a browser](web.md#whats-different-in-a-browser)) |
  | Android, and a browser without it, as on an iPhone | Left out of the settings |
- A tab comes in over 0.16 s and the menu over 0.18 s.

#### Players nearby

A new player knows few names, and `/invite` asks for one. `PlayersNearList` (`client/ui/players_near.h`) lists the
players in view on the right half of three tabs, where a click on a row asks that player.

| Tab | A click | Who is left out |
|---|---|---|
| Party | Asks them to join, for the leader and for a player without a party | Members of the party |
| Guild | Asks them in, for officers and the leader | Players in a guild |
| Friends | Adds them to the friends | Friends |

- The nearest player comes first as the tab opens. The rows keep their places from then on, since they would swap
  under the pointer while people walk, and those who come into view go to the end.
- A row says that the player was asked for 8 s (`kAsked`), and takes no click in that time.
- Players of another faction are left out in Campus Martius, where they are enemies.
- A party or a guild that needs the second column for the members takes it back, and a phone has one column.

![The Party tab of a player without a party, with eight players nearby at the right](screens/players-nearby.webp)

### Windows over the world

The bag, on I, is a separate window, from which items are dragged onto another slot, into a trade or
onto the ground. Talking, teachers, merchants, quest givers, heralds, trades, duels, the chat and the
events have windows over the world as well.

- `BeginPanel` draws a window on a slab of charred wood. A window is dragged by the title, and one without a
  title, such as the bag, by the upper edge. `looks::Reink` goes over the vertices of a window once it's built
  and turns the colors of `theme.h` into the inks of the ground behind them, which covers ImGui's widgets. What `AsDrawn`
  or `OnSheet` drew, such as an item's place or the picture of a quest, keeps the original colors.
- What a merchant sells and a trainer teaches is in rows that scroll under the title, in two columns from six
  on (`Shelf`, `client/ui/shelf.h`). [The Merchant](npcs.md#the-merchant) has a tab per kind of item, and the shelf
  takes the size of the longest one in all of them, which keeps the window in place. A row says what the item
  does, or the damage, the reach and the rest of the skill. A price the player can't afford is red.
- An item that can be worn says what it would change. The foot of the bag has the first three changes of the picked
  item, and the tooltips of the bag, the Character page and the Merchant have all of them under "Once worn".
  `ChangesWith` (`client/ui/gear_change.h`) takes `WorthOf` of the gear with the item on and subtracts `WorthOf` of the
  gear as it is. It follows the server in where an item goes, which puts a second weapon into a free off hand and takes
  both hands for a two-handed one. Gains are green and losses red, and a green arrow in the corner of a slot marks an
  item that makes something better and nothing worse. An item for an empty slot leaves the changes out where the lines of the item
  already say the same. A bag of 36 such items takes about 15 µs a frame on an M4 Pro.
- A row of the Merchant begins with what the player has of the item, "In use" for a worn one and the count of those in
  the bag. Once a purchase has arrived in the bag, the row says "Bought" in place of the price for 1.6 s, the count goes
  up, and the [sound of loot](sound.md#sound-effects) plays (`MerchantWindow::Receive`). Online that is a round trip after the click.
- `client/shaders/slab.frag` shades the wood in the shape that `looks::Slab` cuts. The grain is the contours of
  noise stretched along the window, faint in the middle where the words are and stronger toward the edges, and
  a warm light falls on the corner of the title. A window without a title has 35 percent of that light and a
  tooltip 40.
- An item lies in a dark hollow with a pool of light in the middle (`looks::Hollow`), which sets off dark items.
  The edge is mustard for the item under the mouse, and green or red for a dragged item that fits there or
  doesn't.
- The window of an NPC opens to the right of the player and the NPC as the camera shows them, or to their left when
  the right side has less room (`BeginMeeting`, `client/ui/meeting.h`). On a screen that is taller than wide it opens
  under them. It stays where the player drags it, and it closes once they walk more than 6 m apart.
- A window over the world fades a little once left alone for 3 s (`kLeftAlone`), over 0.6 s, to 95
  percent. The mouse over a window, or something in it in use, such as a field being typed in, brings it back
  at once, and a window that opens starts whole. `FadeWhenLeftAlone` thins the alpha of each vertex
  the window and the windows inside it drew.
- A window wider or taller than the screen shrinks to it, and one left past an edge by a smaller
  screen or a larger interface size comes back inside (`KeepInside`, in `theme.cc`).
- A tooltip is on the same wood, 16 points right of the mouse and 10 below, times the interface scale, at 1.5
  times the least (`MouseCursorScale`), which keeps it clear of the pointer. ImGui's `ScaleAllSizes`
  rounds that multiple down, which under a scale of one put tooltips under the pointer.
- What is longer than the window has an arrow at the edge with more beyond it, in place of a scroll bar
  (`ShowMore`, in `dark.cc`). A click on the arrow scrolls four fifths of the window that way and holding it goes
  on, as the mouse wheel does. The click doesn't reach what is scrolled under the arrow.
- Text fields are a `TextBox` (`client/ui/text_box.h`), a dark block cut by hand like the buttons, with 18 points
  at the sides of the text and 12 over and under it. The ridge along the foot turns ochre while someone types in
  it, and red where the login found a mistake. The chat and a small screen have less over and under the text.
- Escape closes one thing at a time, which is the menu, then the window of whoever you're talking to,
  then the bag. After that it drops the picked target, and then it opens the menu.
- A target goes by 50 m away, where the name over it ends too (`InSight`, `client/render/picking.h`). The target frame would
  otherwise stay over the town that the player has gone back to, and the bars wouldn't draw back.

### The HUD

![The HUD in the square of Kindlewick, with the minimap, the quests and the events along the right edge](screens/hud.webp)

- Drops show the names of the items over them (`client/ui/drop_names.cc`), for those of the player within
  6 m and for the one under the mouse, up to eight. Names that would overlap move up, with a thin line
  down to their item.
- A click or a tap on a drop picks it up. F takes the drops in reach, unless a gate or a standing glass there
  takes the key.
- A click on an NPC talks to them within 4 m. From farther away, up to 30 m, the player walks over first and the talk
  opens 3 m before them (`App::Greet`). A click on their mark on the map does the same from anywhere in the land.
  The walk turns after an NPC on a [round](npcs.md#rounds) each time they get 1 m ahead (`App::ReachForNpc`).
  Movement keys end the walk, and in a fight a click beside the target lets go of it instead.
- As a talk starts, the camera turns round the player until it shows both, if a wall, the back of the player or the
  edge of the picture hides the NPC, or if it is more than 20° behind their profile (`TurnToShowBoth`,
  `client/render/talk_view.h`). It tries a turn in steps of 10° and takes the shortest, or one up to 8° longer for each
  meter more between the camera and the player, up to 5 m. A stall, a lamp post or a sign before one of the two is
  worth 40° more (`LandScene::FurnitureNear`). Of 2,112 views beside the people of Kindlewick 54% take a turn, of 31° on
  average. After a walk it's the turn for the place where the walk ends, since the talk opens a meter before that.
  It takes 0.7 s and ends as soon as the player turns the camera. The window opens beside the
  places that both have after it, and to their left where it would cover the quests under the minimap (`BesideBoth`,
  `client/ui/meeting.h`).
- F also talks to the nearest NPC within 3 m, or pets an animal, with the key and the name shown over the hotbar
  (`App::OfferKey`). A phone shows a button in place of the key. The prompt stays away in a fight, while a window
  of an NPC is open, and as long as drops are in reach.
- In a talk and in the window of a quest giver, F presses the main button, which has the key on a corner
  (`AnswerButton`, `client/ui/meeting.h`). It turns the pages, takes a quest or turns it in, and closes
  the window where nothing else waits for an answer. Gates, seats and drops get the key back once it is closed.
- Your health is over the hotbar, with the number large at the left, and your experience is a bar along the foot
  of the screen with a mark for each tenth of the level. The target is at the top middle, and a boss has a carved
  skull beside the bar, with marks where the phases change. The party's rows have the names, with a bar of
  health under those who are alive. A phone shows up to four hoods with bars, in the colors of the members' cloaks.
- A thin chalk line under your health fills up over the cooldown of a dash and fades within a quarter of a
  second once it is full (`DrawDash` in `client/ui/looks/fight.cc`). On a mount with wings, whose rider can't
  dash, the line is the flight time that is left.
- Your health, your experience and the hotbar are hidden while you're dead, and the touch controls with them.
- The bars and the hotbar draw back while you're well, out of a fight and have no target (`looks::Stir`),
  and come up again at once. A slot with a skill keeps 88% of full strength at rest and an empty one 25%.
- The end of a bar's fill runs out in splinters, and the health lost in the last moment is in bone. Health is in
  two tones of blood, the lighter one along the upper part (`looks::BloodMeter`).
- A skill that can be used has an ember light at the foot of the slot, or of the round button on a phone
  (`looks::FootLight`). It is gone while the skill is on cooldown or lacks a target. The labels of the keys are chalk
  on a dark chip.
- Names go to those the player asked for in the settings, then the party, then up to six enemies within
  22 m, then up to six others within 11 m, where there's room between the names and the HUD
  (`looks::Settle`). A hurt monster has a meter, and the target a crystal. Heads behind the ground, a
  house, a tower or a tree lose theirs, which `Sight` tests against the land's shapes. Stalls, wells, fountains and
  rocks lower than 6 m leave them shown.

  | Over the head of | Name | Besides |
  |---|---|---|
  | You and your party | Mustard, or blue for guildmates during a guild war | |
  | Your guild | Blue | |
  | Players you may attack (`Enemy` in `client/render/picking.h`) | Red, or none in Campus Martius | Crossed swords up to 45 m off, and a meter of health where the name shows or once they are hurt |
  | Other players | Bone | Their guild, with names of players on or the pointer over them |
  | Monsters | Orange, or bone for those of your faction in Campus Martius | A meter once they are hurt |
  | Townspeople | Olive | A scroll for a quest |

- Words over the world have a dark edge, and `looks::Dusk` lays still smoke behind the party, the chat, the
  quests, the events and the target, which keeps them readable over snow and grass at noon. It
  fills their box and fades out within 24 points of it.
  `client/shaders/smoke.frag` shapes and shades it as the smoke of the announcements, from noise that is
  worked out once into a texture of 256 pixels a side.
- The compass (`client/ui/compass.h`) is at the top in all lands, on the same smoke and with a larger N.
  It covers a quarter turn either side of the camera heading, with the picked monster, quest NPCs,
  the places that quests ask to visit, the closest haunt of their monsters, gates and the walk target, and
  the distance to the one nearest the middle. Markers behind you wait at the ends. "Compass" on the
  Interface page of the settings turns it off, and the frame of the target moves up into the free space. On a
  phone, the board of Campus Martius is there instead of the compass.
- `LayOut` (`client/ui/layout.h`) places the pieces for the size of the screen, a phone's safe area and
  the interface scale. The top left stays free for announcements. On a computer, the smoke of the
  minimap, the quests and the events ends at the same distance from the right edge, and the slots of
  the hotbar are level with the foot of the events. The events are as tall as the chat unless the
  screen is narrow, where both move up over the hotbar.

  ![The foot of the screen, with the chat, the hotbar and the events at one height](screens/hud-foot.webp)

- The board at the top left (`client/ui/battle_board.cc`) has a countdown and a title in ochre. A phone
  shows the board of Campus Martius alone. `LayOut` keeps 76 points of height free for that one there and 230 on a
  computer, 150 for a guild war and 232 for a dungeon, whose goal can take two lines, and moves the
  announcements and the party under it. With a party, the list of members comes right below the board on a computer, and the
  announcements are at the right of the list.
- The list of the party (`client/ui/party_window.cc`) shows up to ten members (`kShown`), and fewer where less room
  is left above the chat (`Layout::party_foot`). It scrolls when there are more, as in the party of a whole guild
  during a war.

  | Where | Title | Under it |
  |---|---|---|
  | Campus Martius | The name and the time to the end of the battle, or of the lobby | A row per faction by rank, with the score, a bar of it as a share of the highest, kills, towers and standards. A phone has them side by side, without the bar |
  | A dungeon that closes | The name | The time until it does as 00:18:42, in large numbers, and the goal of the [stage](dungeons.md#stages) with how much of it is done |
  | Elsewhere, during a guild war | The two guilds with "vs" between them, yours in blue at the left and the enemy in red | The kills of both, a bar that their shares of all kills divide, and the time to the end |

- Announcements (`client/ui/announcements.cc`) are written in chalk on dark smoke at the top left, which
  leaves the middle of the screen to the fight. They tell a land or a town on arriving, a town on
  walking in after at least 20 s outside (`TownGate::kAway`), a crossing likewise, a level, a finished
  quest, a new skill, the two sides of a guild war as it starts or as the player comes to one, and the
  result of one that ended while they played (`WarNews`). One comes in over 0.9 s (`kComes`), stays for 3.2 s (`kHold`), or 1.3 s with another
  waiting (`kHoldBusy`), and blows away over 1.4 s (`kGoes`), after which the next one comes.
  - The words end 34 points before the frame of the target (`kSaidBeside`, `client/ui/layout.cc`), whose smoke
    reaches 24 points out. A line that is too long for that shrinks to as little as 70% of the usual size
    (`kLeastShare`) and wraps from there.
  - `client/shaders/chalk.frag` draws both the smoke and the words. The smoke is noise that drifts and
    that is bent by more noise, thickest behind the words, with slanted strokes where it thins out.
    The strokes keep to the screen and are drawn anew seven times a second, as a hand-drawn film is.
  - A letter is an outline, found where the font's texture falls off beside it, filled with two
    layers of strokes and thinned by a noise that stands for the tooth of a blackboard. A line runs
    across from the left at 620 points a second (`kHand`), behind which first the outlines and then
    the strokes appear.
  - ImGui draws the words as usual between two callbacks of the draw list, which turn the shader on
    and off. The smoke has the soot of the windows and the HUD, and the chalk their light lettering.
- A proclamation (`client/ui/proclamation.cc`) is a title across the screen in Grenze
  Gotisch, "carpe diem" on dying, held while the player is dead. The letters rise in 0.055 s apart
  (`kStagger`) over 0.5 s each (`kRise`) above a dark band. Once the letters are in, a gleam whitens
  them in a slanted band that crosses left to right in 1.1 s. It fades over 0.9 s (`kFade`) once the
  player is back.
- The death screen (`client/ui/death_screen.cc`) says under the title what killed the player, and darkens the
  world over the three seconds of the [slow motion](networking.md#slow-motion-on-a-death). The numbers of the last
  hits and the names of drops fade in half a second, before they'd lie across the title. The Respawn button and a
  tip show at the end of the slow motion, and the key that answers people presses the button once the wait is
  over. The tips take turns (`kDeath`, `client/ui/tips.cc`). A player who dies with a healing potion in the bag
  reads which key drinks one, and one of the others at the death after that.

![The health over the hotbar and the experience along the foot of the screen, with a mark for each tenth of the level](screens/experience-bar.webp)

### The mouse pointer

![Seven pointers in chalk with a dark edge, large on grass and at their size on sand, a dark window, corrupted ground and paper](screens/pointers.webp)

- The pointer says what a click would do. It is a sword over a monster, an arrow with a speech bubble over an
  NPC, a hand over an item, a plant or crystal to harvest, a gate, a terminal, a tab or a name in the chat, a beam in a text field, and
  arrows where something is dragged. `Cursor` (`client/ui/cursor.h`) picks it once per frame.
- `DrawPointer` (`client/ui/looks/pointers.cc`) holds the shapes as paths in a box of 100 by 100, in the inks of
  the windows, and rasterizes one on the CPU with 16 samples per pixel. A dark edge goes around the shapes,
  which keeps them readable on snow and at night. A pointer is drawn when it is first shown, which takes a few
  milliseconds.
- The window system moves the picture, through `glfwCreateCursor` on a computer and the CSS `cursor` of the
  canvas in a browser, and it doesn't wait for a frame of the game. It is 32 points wide, with two pixels to a
  point on macOS and in a browser, and the scale of the screen elsewhere.
- GLFW draws a cursor on macOS at one pixel per point, and `tools/patches/raylib-cursor-points.patch`
  makes that two.

### Clicks

A trackpad that taps to click presses and releases the button within a millisecond. raylib compares the buttons at
the ends of two frames, which misses it, and ImGui reads raylib. `MouseButtons` (`client/platform/mouse_buttons.h`)
stands between GLFW and raylib and passes on one change of a button per frame, which gives the release of a tap to
the frame after the press. The world, the menu and the windows see a tap as a short click in this way, on a
computer and in a browser.

### How it's drawn

| Piece | File in `client/ui/looks` |
|---|---|
| Strokes that swell, knife-cut edges and hatching, from a seed | `hand.cc` |
| Blocks, meters and carved words | `carve.cc` |
| The wood of the windows, the hollows for items, the main button and the light under a ready skill | `slab.cc` |
| The shaders of the wood and the smoke, and the noise they share | `shaded.cc` |
| Icons, drawn as paths | `icons.cc` |
| The grounds, and the ink that stands for each color of the theme | `grounds.cc` |
| The frame of a window, buttons and fields | `parts.cc` |
| Lines, levels, rows and words over the dark | `dark.cc` |
| Health, skills, target, party, the stick and a phone's buttons | `fight.cc` |
| Names over heads | `plates.cc`, `sight.cc` |
| The maps, and the texture they're printed on | `chart.cc`, `town_print.cc`, `castle_print.cc`, `woodblock.cc` |
| Item places and stories | `pages.cc` |
| The picture over a quest | `headpiece.cc` |


![Carpe diem and what killed the player over their body, which crumbles between three Ash Skeletons](screens/carpe-diem.webp)

- An edge takes the cuts from a seed, which differs from one shape to the next and stays the same from
  frame to frame. A shape is cut once and kept as vertices, by kind, seed, size and color (`Stamped`),
  and moved to where it's drawn. Text is laid out per frame.
- The picture over a quest (`DrawScene`) is worked out from the land and the monster of the quest, how
  many of them it asks for and the quest id as the seed.
- A skill's icon is one of the drawings in `icons.cc`, found by the Font Awesome code point of the
  skill's `icon`, or that glyph where there's no drawing for it. A skill that the player made has the icon of the
  shape or the last move, with the icon of the element in the corner (`mark` and `mark_color` of the `Look`).

  ![Bolt, Nova and Cone in fire, frost and lightning, and three skills made of moves](screens/skill-icons.webp)
- All fonts get the pixels per point of the screen at the start of a frame (`ShareDensity`). ImGui sets
  them on a font as it's pushed, while `ImDrawList::AddText` also takes a font that hasn't been pushed,
  whose letters would come out at one pixel per point, as on the left of the picture.
- `GuiRenderer` (`client/ui/gui_renderer.h`) uploads what ImGui laid out once per frame, in one vertex
  and one index buffer, then draws the commands of ImGui from them. rlImGui, which still loads the fonts,
  sent off raylib's batch at each change of texture or clip instead, and an open bag changes texture
  once per item. Lists longer than 65,536 vertices work, since the renderer takes ImGui's `VtxOffset`,
  and what's between two callbacks goes through raylib's batch with the shader they put on.

![The name of an item on a Retina screen, at one pixel per point on the left and at two on the right](screens/font-density.webp)

## The map and the minimap

`CutLand` (`client/ui/looks/chart.cc`) draws a land's map once, as the land is built, from the terrain.
The coast, the hills, the trees and the roads are cut in ink on a texture of 6 pixels a meter for a land
512 m across, or 4 on a phone, which both maps turn into chalk on a dark ground (`LandMap`,
`client/ui/map.h`, and `chalked.frag`). Under the ink goes a wash for the water, blue or dark red for lava, on a
texture of a pixel a meter (`WashOf`). It is strongest at the shore, thins out by 45% down to 6 m of depth, and
tells the sea and the rivers from the land, whose lines look alike. A town comes from the entry in the world file (`CutTown` in `town_print.cc`), with the
streets and squares as one shape, the wall as stakes or stones, and a small shape to a building, which goes
by the building's kind. Lamps, flags and props are left out. A bridge is drawn over the river with the
planks and rails, a little wider than it is (`CutBridges`).

A castle is on a second texture over the land's (`CutCastle` in `castle_print.cc`), at 6 pixels a
meter, and it comes from the floors, walls and roofs that players walk in
([Storeys](castles.md#storeys)). In the open it shows the roofs and the towers from the south. Under a
roof it shows the storey you're on, cut at 1.4 m over the floor, with the walls, doorways, stairs and
furniture (`LevelAt`). The map keeps the last five it cut. The maps then leave out the NPCs on other
storeys, apart from those with a quest, and a click on the Map walks to the storey it shows.

In a world with [joined lands](worlds.md#joined-lands) the maps have a sheet for each of them (`LandMap::Add`),
cut once as the world loads, and they lie next to each other as the lands do. The gates, the names and the
party are those of all sheets. A drag goes from one land into the next, and the wheel zooms out until all
three fit, with the names of the lands in place of the towns.

The Map takes the whole screen under the tabs and opens around you, with your land from one side of the screen
to the other. It fades out under the tabs and around the name and the coordinates at the top left (`ChartFade`
in `client/ui/looks/chart.h`, drawn by `chalked.frag`), and a sheet fades over the last 44 m at the sides where
no other land goes on (`LandMap::DrawSheet`). Zooming out makes the lines of a sheet thinner than a pixel, and
the shader raises their strength by as much as the texture shrinks. The marks that wait on the rim stay inside
the fade and beside the name (`OnRim`).

While the pointer is over the Map, the coordinates of the place under it follow those of the player at the top
left, in whole meters from the middle of the land there (`SpotAt` in `client/ui/map.h`). They are of the place that a
click walks to, and have the name of the land in front when it's another one than the player's. They are left
out past the edges of the lands, over the tabs and on a touch screen.

![The Map page at the border of the Meadows and the Ashlands](screens/map-joined.webp)

Of the other players, the maps show the party alone (`ComradesOn`). A member in sight stands where the world
has them, and one further away where the server last said ([Parties](parties.md)), while the server sends
the place of nobody else at that distance.

| | Minimap | Map |
|---|---|---|
| Area | a square of 25, 45 or 80 m around you (plus, minus, wheel) | the whole land or the joined ones, which a drag moves and the wheel zooms |
| Gates, NPCs, quest marks, places to visit, haunts, walk target, party, you | yes | yes |
| Monsters | the picked monster | the picked monster |
| Names of the party | | yes |
| Names of the people with a mark | | where they have room |
| Names of the town, of a crossing and of the lands the gates lead to | | where they have room, and for the gates of a crossing once zoomed in |
| Past the edge | the picked monster, quests and the closest haunt wait on the rim | |
| Up | north, or the camera heading (Interface page), with an N on the rim where north is | north |

The marks of quests are ochre, as on the compass, which tells them from the red roofs. An exclamation mark is a quest
to take, a question mark one to turn in, a speech bubble a person to meet and a folded map a place to visit. A ring
with claws is a haunt of [monsters to kill](quests.md#monsters-to-kill). On the Map the arrow of the player has a dark
disc, which lies under the marks of the people who stand there (`Roundel` in `client/ui/looks/chart.cc`).

![The Map of Kindlewick with a quest to turn in to the Storyteller and two to take](screens/map-marks.webp)

![The minimap in Kindlewick, with the N on the rim](screens/minimap.webp)

- "Minimap" on the Interface page turns with the camera, stays with north up or hides it, moving the quests up into the corner.
- A land whose entry in the world file says `minimap: false` hides both maps, as Campus Martius does in
  the lobbies and on the field, where they would give away the other side
  ([Lands and gates](world.md#lands-and-gates)). The Map tab says there that nobody has drawn a map of
  the land, and the quests move up into the corner. A phone's battle board takes the minimap's room this
  way (`HudParts::minimap` in `client/ui/layout.h`).
- A double click on the minimap opens the Map tab, and a click on the map walks you there, into a
  [joined land](worlds.md#joined-lands) too (see [Walking by yourself](worlds.md#walking-by-yourself)). On a bridge
  the walk ends on the deck, for as wide as the map draws it, and on a house or a statue beside it, up to 8 m
  away (`StandingOnMap`). A click on deep water [swims](movement.md#swimming) there,
  or to where the [current](movement.md#the-current-at-sea) starts for one farther out. Lava and the islands in the sky
  aren't walked to.
- An NPC is a dot on both maps, with a coin in place of the dot for one who sells and a book for one who teaches skills
  (`SignOf`, `client/ui/looks/chart.cc`). A mark of a quest takes the place of both. The Map has the names of NPCs with a
  quest, and from 5 points a meter those of the others. A name is under the mark, or over it where another name or mark
  is below, and is left out where neither place has room (`LabelsOn`).
- The mouse over the mark or the dot of an NPC shows their name (`NpcOnChart`, `client/ui/looks/chart.h`). A click
  walks there, and the map makes room for the talk once the player is beside them. The name of a mark takes the
  click too. A click counts up to 18 points from the middle of a mark and 10 from a dot, a tap on a touch screen up
  to 24, and the closest of two NPCs gets it.
