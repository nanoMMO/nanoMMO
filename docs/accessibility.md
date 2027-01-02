# Accessibility

What the game does for players with a disability, on a computer, on a phone and in the browser, with what is
still missing. The settings are on the Accessibility page of the menu (O) and are kept under `access` in
`settings.txtpb`.

The target is level AA of the [Web Content Accessibility Guidelines](https://www.w3.org/TR/WCAG22/), WCAG 2.2.
They are written for pages, and the parts on contrast, flashes, motion and keys fit a game as well.

| | On a computer | In a browser, and in the iPhone app | On an Android phone |
|---|---|---|---|
| [Less motion](#motion-and-flashes), [more contrast](#text), [colors](#colors) | Yes, and the first two follow the system on macOS and Windows | Yes, and the first two follow the system | Yes, set in the game |
| [Size of the interface](#text) | Up to 200% | Up to 200%, and 150% on a phone | Up to 150% |
| [Other keys](#choosing-the-keys) | Yes | Yes | Yes, with a keyboard |
| [Without a mouse](#the-menu-and-the-windows) | Yes, except for trading and sorting items | The same | Touch does all of it |
| [A gamepad](#a-gamepad) | Yes | Yes | It should, and I haven't tried one yet |
| [Read aloud](#read-aloud) | macOS, Windows and Linux | Yes, and through a screen reader | Not yet |

What is missing for all of them is a way through the world for somebody who can't see it, and a mark on the screen for
what is heard from behind the camera, such as a monster that strikes there.

## Motion and flashes

A heavy blow moves and lights up the whole picture, which can bring on dizziness, a migraine or a seizure.

| Effect | What it does | Strength, `ScreenMotion` |
|---|---|---|
| Shake | Moves the camera by up to 0.2 m per `size` of the skill's `SHAKE` | `blows`, the slider Screen shake on the Graphics page |
| Flash | Draws the frame in two tones for 50 to 70 ms, in three skills | `blows` |
| Split colors | Pulls red and blue apart at the edges | `blows` |
| Zoom | Brings the camera closer during a skill | `zoom` |
| Lightning | Lights up the sky and the land twice in 0.45 s, and as [fireworks](sky.md#shows-over-the-lands) burst | `lightning` |

![Less motion on the Accessibility page of the settings, with a note on what it takes away](screens/less-motion.webp)

- Less motion on the Accessibility page takes all five away (`MotionOf`, `client/render/graphics.h`). The bolt, the
  thunder and the marks on the ground stay, as a player reads the fight by them.
- With less motion the camera cuts to the view of both people [in a talk](interface.md#the-hud), in place of a turn
  over 0.7 s.
- Until the player sets it, the switch follows the system. `ReadSystemPreferences`
  (`client/platform/system_preferences.h`) asks at the start and again as the window gets the focus, since the
  settings of the system are another window.

  | System | The setting |
  |---|---|
  | macOS | Reduce motion, under Accessibility and Display |
  | Windows | Animation effects, turned off |
  | A browser | `prefers-reduced-motion`, which it takes from the system |
  | Linux and Android | None yet, and the switch in the game does it |

- WCAG 2.3.1 allows three flashes within a second. Stormcaller, Scorched Earth and Heart of Stone have one
  each and take 20, 35 and 40 s to be ready again, and a client draws the flashes of the local player alone.
  A bolt lights the land up twice in 0.45 s, and the next one comes 3.3 s later or more (`Weather::Update`).

## Text

| Setting | Page | What it does |
|---|---|---|
| Size | Interface | 75% to 200% of all texts, buttons and windows, 95% at the start |
| More contrast | Accessibility | Brightens the quiet texts and lines, and puts a dark ground behind the words over the world |
| Speech bubbles, Names over heads | Interface | Choose what is written over the world at all |

![The settings at 178% in a window of 1280 by 720](screens/large-text.webp)

- The windows need 540 points of height, which leaves the full 200% to a window of 810 points or more. On a lower one
  the size stops earlier, at 178% with 720 points, and a phone keeps the 150% that it had (`InterfaceScale`,
  `client/ui/theme.cc`).
- With fewer than 760 points left, the menu takes the arrangement of a phone, with one column on the settings pages,
  and with fewer than 640 the minimap shrinks and lists the first quest alone (`GameMenu::Arrange`, `PlaceOnDesk`).
- Small text has 4.5:1 or more against the dark wood of the windows, and a test computes it from the colors in the code
  (`client/ui/looks/contrast_test.cc`).

  | Color | Used for | On the darkest wood | With More contrast |
  |---|---|---|---|
  | `kChalk` | Text | 14.3 | 14.3 |
  | `kAsh` | Descriptions | 8.9 | 8.9 |
  | `kOchre` | Prices, names, marks | 8.4 | 11.7 |
  | `kDust` | Hints and small labels | 6.1 | 8.9 |
  | `kVermilion` | Warnings, and what is missing | 5.0 | 8.8 |

- More contrast follows the system in the same way as Less motion. macOS calls it Increase contrast, Windows has
  contrast themes, and a browser answers `prefers-contrast`.
- With it on, `Readable` (`client/ui/looks/dark.h`) swaps the three weaker colors, `Dusk` draws a solid ground in place
  of the smoke behind the HUD, and a window stays solid while you leave it alone.

## Colors

About one man in twelve sees red and green differently. Colors on the Accessibility page has the usual ones, a set for
red and green (protanopia and deuteranopia) and one for blue and yellow (tritanopia).

| Color | Also told by | Usual | Red and green | Blue and yellow |
|---|---|---|---|---|
| Name of an enemy player | Crossed blades over it | `#F05C3E` | `#CE624A` | `#F04E40` |
| Name of a monster | The level in front | `#EB7858` | `#F8EC54` | `#C482EC` |
| Name of an NPC | | `#B2C26E` | `#9884F0` | `#8CAC60` |
| Damage that you take | A minus in front | `#E24A3A` | `#D65C38` | `#E24A3A` |
| Healing | A plus in front | `#96CE68` | `#78B0FF` | `#6ECE82` |
| Guild chat | `[Guild]` in front | `#CCDEB8` | `#88BEE8` | `#82CE78` |
| Whispers | From or To in front | `#FFBA9E` | `#F4D654` | `#FA96BE` |
| What the server refuses | | `#FF8268` | `#EC7846` | `#F0604C` |

![The square with the usual colors on the left, and with the set for red and green on the right](screens/color-sets.webp)

- `InSet` (`client/ui/looks/palette.h`) swaps a usual color for the one of the player's set as the interface draws it.
- `client/ui/looks/palette_test.cc` turns the colors into what each kind of color blindness sees, by the matrices of
  [Machado, Oliveira and Fernandes](https://www.inf.ufrgs.br/~oliveira/pubs_files/CVD_Simulation/CVD_Simulation.html),
  and measures how far apart two of them are in CIE76. It fails under 20. In the usual colors an enemy and a monster are
  9 apart for someone with protanopia, and 67 in the set for red and green.
- The colors of the factions stay, as each faction has flags with an emblem, and the ones for the rarity of an item
  stay as well.

## Keys, mouse and touch

The Controls page has how the camera turns, over the list of keys. `ControlSettings`
(`client/platform/controls.h`) keeps it, under `controls` in `settings.txtpb`.

![Camera speed and Up lowers the camera on the Controls page](screens/controls-page.webp)

| Setting | Values | What it does |
|---|---|---|
| Camera speed | 25% to 300%, 100% at the start | Multiplies the turn and the tilt of the camera, by the keys, the mouse and a finger alike |
| Up lowers the camera | Off at the start | Turns the tilt around for all three |
| Run from one press to the next | Off at the start | Shift starts the run and ends it, which leaves one key to hold in place of two |
| Walk on after a press | Off at the start | A press of W walks ahead until the next press of W, A, S or D |

R picks the nearest monster and goes on to the next ([Fighting](gameplay.md#fighting)). With Strike on 1, which runs up
to the target first, a whole fight works from the keyboard.

### Choosing the keys

The list on the Controls page changes the keys as well. A click on an action, followed by a key, gives it that key,
and the action that had the key gets the old one in return. That way each action keeps one key, and a key has one
action.

![The list of keys on the Controls page, where Walk to the right waits for a new key](screens/choose-a-key.webp)

```
  settings.txtpb           ControlSettings::keys          KeysInUse()
  controls {        --->   KeyTable, 37 actions    --->   KeyPressed(Action::kBag)   Input, GameMenu, App
    keys {                 Give() swaps two keys          KeyName(Action::kBag)      help, tips, hotbar, hints
      key: "bag"
      value: 66
    }
  }
```

- The file keeps the changed ones alone, under the names of `CodeOf` (`client/platform/key_table.h`). A new action in
  a later version whose usual key is taken gets the free one.
- A key is a place on the keyboard, as in GLFW, and W A S D are where a French keyboard has Z Q S D. A computer shows
  the letter that is printed there. A browser shows the American one, since a page can't ask for the layout in Safari
  and Firefox.
- The texts of the game take the keys from the same table. A tip is written as `Hold $0 to jump higher` with
  `Action::kJump` beside it, and `Keyed` (`client/ui/key_names.h`) puts the name of the key in.
- Escape, Enter, Tab, Ctrl, Cmd, Alt, F5 and F11 stay as they are. The game or the browser needs them
  (`KeyTable::MayHave`).
- Arrows left and right turn the camera beside Q and E, until the player gives them to another action. Someone who
  walks with the arrows gives the four of them to the four walks.

### The menu and the windows

The menu and the windows work without a mouse. Tab goes into the window in front, and from there these keys belong to
it (`client/ui/control.h`).

| Key | What it does in a window |
|---|---|
| Tab, and with Shift | Goes to the next control, or to the one before |
| Arrows | Go to the control beside this one, or move a slider and a choice to the left and the right |
| Enter or Space | Presses it. On an item of the bag this opens a menu, to use, wear, split or drop it |
| 1 to 9 and 0 | Put the skill with the focus on the hotbar, on the Skills page |
| Escape | Closes the window |

![The menu of a potion in the bag, opened with Enter, with the outline on Use](screens/keyboard-bag.webp)

- The control with the focus has a light outline, at 14:1 against the windows, and shows what a mouse over it would
  show, such as the tooltip of an item. A click hides the outline.
- Until Tab is pressed, the arrows turn the camera and the tabs of the menu, and Space jumps, as before. With a window
  in front Tab goes into it, and M opens the map there.
- A part of a window that can be pressed is a `Control`, which is `ImGui::InvisibleButton` with
  `ImGuiButtonFlags_EnableNav`. A plain `InvisibleButton` is left for what the mouse alone does, such as turning the
  figure on the Character page. A scrolling part needs `ImGuiChildFlags_NavFlattened`, or the arrows stop at the edge.
- Trading with another player and moving an item to a chosen slot still take the mouse, as both drag the item.

### A gamepad

A gamepad plays the whole game, and with it the devices that reach a computer as one, such as the Xbox Adaptive
Controller. Up to four are read as one, since a player may use two devices at a time, or play with a helper.

| Button, by the name on an Xbox controller | In the world | In a window |
|---|---|---|
| Left stick | Walks, and runs at the edge | Walks, except in the menu |
| Right stick | Turns the camera, and zooms with LT held | The same, except in the menu |
| A | Jumps, and rises in water or on wings | Presses the control with the focus |
| B | Dashes, and dives | Closes the window |
| X | Talks, turns the pages of a talk, picks up, harvests, sits down, goes through a gate | The same |
| Y | Gets on the mount, or off it | The same |
| LB | Picks the nearest monster, and the next one | Turns to the page before, in the menu |
| RB | Slot 2 | Turns to the next page, in the menu |
| RT | Slot 1, and strikes for as long as it is held | The same |
| D-pad | Slots 3 to 6, from the top and clockwise | Goes to a control, and moves a slider or a choice |
| LT with RT, RB, up or right | Slots 7 to 10 | |
| LT with down | Drinks a healing potion | |
| L3, R3 | Runs, opens the bag | The same |
| Back, Start | Opens the map, opens the menu | The same, and Start closes the window |

![The hotbar with the names of the buttons, and the bag with the focus on a sword](screens/gamepad.webp)

```
  raylib            client/platform/gamepad.h         the rest of the game
  4 gamepads --->   ReadPads(), as one state
                    Gamepad::Update()          --->   KeyPressed(Action::kJump), as for a key
                      a button has one role           Input::Movement(), CameraTurn(), CameraTilt()
                      from press to release    --->   ImGui, as the arrows, Enter, Tab and Escape
```

- The hotbar, the hints and the help name the buttons as long as the gamepad was used last, and go back to the keys with
  the next key or move of the mouse (`KeyName`, `client/ui/key_names.h`).
- A button keeps the role that it had as it went down. A press of A that closes a window doesn't jump, and a slot
  stays held after LT goes up.
- Taking the gamepad out, or going to another window of the computer, releases all of it, and the figure stops.
- The buttons are fixed. The settings of the controller, in the Xbox Accessories app or in Steam, change them for
  somebody who needs another order.
- Writing in the chat takes a keyboard.

### Walking on

A walk that goes on this way (`StayingKeys`) follows the camera, which Q and E turn, and lasts while you write in the
chat. It ends as the menu opens, as you die, and with a click on another place to walk to.

## Read aloud

The interface is drawn on the graphics card, where a screen reader finds one window without words. Read aloud on the
Accessibility page makes the game speak through the voice of the system. It helps people with low vision, and those who
read slowly. Somebody who is blind still can't find the way, since the game has no sound for a road or a wall.

| Setting | Values | What it does |
|---|---|---|
| Read aloud | As the system, On, Off | As the system turns it on while VoiceOver runs on macOS, or a screen reader on Windows |
| Reading speed | 50% to 300%, 100% at the start | macOS reads no slower than about 90% |
| Read the chat | Off at the start | Adds what other players write |

![Read aloud, Reading speed and Read the chat on the Accessibility page, with the focus on the name of the page in the list](screens/read-aloud.webp)

| What is read | When |
|---|---|
| The window, and the control in it with the value and the tooltip | Tab or the arrows reach it, or the value changes. This cuts off the line before |
| What an NPC says, the text of a quest, and an error of the login | It appears |
| The target, with level and health | R or a click picks it, and at 75, 50, 25 and 10% |
| Your health | At 50, 25 and 10% |
| The key that does something here, as "F, Talk to Storyteller" or "F, Go on" | You come into reach, or a talk opens |
| Places, levels, finished quests, what you pick up and what the server refuses | They happen |

Ctrl stops the line, as it does in the usual screen readers.

```
  Control(), Write(), Tooltip(), ...     client/ui/told.h
        |  the words inside the outline of the focus
        v
  App::ReadAloud()                       client/app/reading.cc, with the target, the health and the news
        |  Follow() for what changes, Say() for what happens once
        v
  Narrator                               client/ui/narrator.h, one line after the other
        |  a newer line about the target takes the place of the one that waits
        v
  Voice                                  client/platform/voice.h
        +--> macOS      AVSpeechSynthesizer
        +--> Windows    SAPI
        +--> Linux      spd-say, which speech-dispatcher brings
        +--> browser    speechSynthesis, and two live regions in the page
```

- A browser gets the lines in two ARIA live regions with the setting on or off, and NVDA, VoiceOver or TalkBack reads
  them from there with the voice that the player knows. Read aloud adds the voice of the browser, for those who have no
  screen reader running.
- Text goes to the voice as the player sees it, in the language of the interface. A password is left out.
- The Android client has no voice yet ([#612](https://github.com/nanoMMO/nanoMMO/issues/612)).

## The pages

The page of the browser client, the website and these docs are HTML, which a screen reader reads without extra work.

| Page | What helps |
|---|---|
| The browser client, `client/ports/web/shell.html` | The canvas has the role `application` and a name, Tab reaches it, and "Loading" is told as it changes. The page can be zoomed from the menu of the browser, while a pinch on the canvas zooms the camera |
| The website, `web/resources/views` | Each page has a title that names it, and the keyboard scrolls a table that is wider than a phone |
| The docs, `docs/theme` | Links in a text are underlined, the search and the progress bar have names, and the arrows scroll wide tables |

`tools/accessibility/check.mjs` runs [axe](https://github.com/dequelabs/axe-core) on eight pages of the docs and on the
page of the browser client, on the sizes of a computer and a phone, and CI fails on a finding
([Accessibility checks](checks.md#accessibility)). axe finds what a program can measure, such as a missing name or a weak
contrast, and leaves the order of the focus and the sense of the words to a person.
