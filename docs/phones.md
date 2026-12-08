# Phones

The client in a browser ([The client in a browser](web.md)) plays on a phone too. It has touch
controls, a layout for a phone held on its side, and a text bar of the page's own for typing. The
same C++ draws the game on a computer and on a phone, and a few places ask `TouchScreen()` which one
it's on. The Android app has the same controls and layout, with a text bar that the client draws
([The client on Android](android.md)).

## Telling a phone

`TouchScreen()`, in `client/device.h`, is false for the client on a computer. In a page, `?touch=1`
in the address turns the touch controls on and `?touch=0` turns them off. Without either, they're
on for a screen whose pointer is a finger, as CSS's `(pointer: coarse)` says, and from the first
time a finger touches the screen, as on a laptop with a touchscreen. There's no setting for it yet.

## Fingers

| Touch | Does |
|---|---|
| The stick, in the bottom left | Walks, and pushed far, runs |
| A tap on the ground, or a place on the map | Walks there, round what's in the way |
| A tap on a monster or an enemy | Picks it |
| A tap on someone | Talks, teaches or gives a quest |
| A tap on the target's frame | Lets go of what's picked |
| The big button, in the bottom right | Swings what you hold, running up to what's picked first |
| The buttons round it | The skills, a page at a time, with the last one turning the page |
| A finger dragged across the world | Turns the camera round and up |
| Two fingers pinched | Zoom in and out |
| The bag's button, and the menu's | The bag, and the menu, which lists the windows |
| A tap on an item, twice | Uses it, or wears it |
| An item held for half a second | Its menu, where Split moves half a stack |
| A tap on a text field | The page's text bar, and the phone's keyboard |

A page tells the GUI of its first finger alone, as the mouse, and raylib calls a second finger the
right button, which is why the client keeps track of each finger (`Fingers`, in `client/touch.h`),
by its id, from raylib's touch points. A finger belongs to what it landed on, a window, one of the
touch controls, the stick's zone or the world, in that order, and keeps it until it lifts. A thumb
that walks off the stick into the world keeps walking, and a thumb on the stick and another finger
on a skill both act.

- A finger the world owns that lifts within 0.3 s, within 12 points of where it landed, is a tap,
  and one that's gone further is a drag, which turns the camera at 0.005 radians a point, as the
  right button's drag does on a computer. Two of them pinch, and the camera comes as much closer
  as they spread.
- The stick floats. Its base is where the thumb landed, in the left 40% of the screen below its top
  quarter, and its knob follows the thumb up to 56 points out. Within 12% of that it stands
  still, and past it, it walks the knob's way at full length, at whatever angle, and runs past 75%.
  A half-pushed stick could walk at half speed, as the server takes a length up to one, but the
  animator's gaits and the client's prediction have the keys' two speeds.
- The touch controls are in the screen's own points, CSS pixels in a page. A skill's disc is 52
  across and the attack button 72, past the 44 Apple's guidelines ask for, whatever the interface's
  scale.
- The GUI still has the first finger as its mouse, which keeps windows, sliders and the bag's drags
  working. Before rlImGui hands it over, the client tells ImGui its mouse is a touch screen, which
  has no hover before a press, with a drag that starts 12 points out and a double tap that can land
  24 from the first. A finger held still on a window for half a second is a right click, and once a
  finger has lifted, the mouse goes off the screen, so a tooltip doesn't stay up.

## A phone's layout

A phone is played on its side. The 3D view, the HUD and the windows are laid out for a wide screen,
and a phone held upright gets a card asking for it on its side, with the game going on behind it.

At a phone's height the interface is at its smallest scale, 0.75, and the help, the settings and the
quest log fit, but the edges don't. The hotbar, the chat and the round buttons along the bottom of a
computer's screen are wider than a phone, and you, the compass and the minimap along the top are
too. `LayOut` (`client/layout.h`) works out where each piece goes for the screen, its safe area, the
interface's scale and whether it's a touch screen, and each piece is drawn in its place.

| Piece | On a computer | On a phone |
|---|---|---|
| You | Top left | Top left |
| The chat | Open, bottom left | Closed, as a button under you, and open under the buttons |
| The round buttons | Character, bag, quests, guild, crafting, map, help and the menu, bottom right | The bag's and the menu's, beside the chat's |
| The quests | Under the minimap | The first one, under the buttons, while the chat's closed |
| The compass | Top middle | Between you and the minimap, as wide as the room there |
| The target's frame, and a boss's bar | Under the compass | Under the compass |
| Campus Martius's board | Under the target's frame | In the compass's place |
| The minimap | Top right, 100 points round | Top right, 56 points round |
| The skills | Along the bottom | Round the attack button, bottom right |
| The stick | | Its ring, bottom left |

`layout_test.cc` lays out an iPhone SE, an iPhone 16, Android's Medium Phone and an iPhone 16 Plus,
and checks that no two pieces overlap and that each is inside the safe area, and that a computer's
places are where its pieces put themselves before.

### Safe areas

A phone's notch, its rounded corners and its home bar cover the screen's edges. The page's canvas
goes under them, with `viewport-fit=cover` in its viewport, which lets the world fill the screen,
and the HUD keeps clear of them by the safe area (`client/safe_area.h`). The page has a probe,
`#safe-area`, whose padding is CSS's `env(safe-area-inset-*)`, and the client reads it at the start
and each time the screen changes size, as when a phone turns. In the Android app the safe area
comes from Android's insets (`client/android/insets.h`).

The page also turns off the browser's own handling of fingers on the canvas (`touch-action: none`),
and the zoom a pinch would give the page, and has the keyboard cover the game
(`interactive-widget=overlays-content`), so the HUD stays where it is while the player types.

## Typing

A canvas brings up no keyboard, and a phone opens one for a focus inside the player's own tap. A
focus that came from C++ a frame later would open none. That's why, on a touch screen, the seven
text fields go through `TextField` (`client/text_field.h`). ImGui's field shows the text without
taking keys, and tells the page its place, whether it's a password, its hint and its text, each
frame.

The page's side is `client/web/library_nanommo.js`, an Emscripten library. Its own `touchend`
listener on the canvas finds the field under the finger as it lifts, and focuses the page's text bar
there and then, across the top of the screen, above the keyboard, with the field's text, hint and
type, at 16 pixels, which keeps a phone from zooming in. Each change goes back to the field, Enter
or the keyboard's Done ends it as the field's own Enter would, and while the bar's open the game's
keys stop, as they do while ImGui has a field.

The bar's text arrives through the page's events, and a key that comes and goes between two of the
game's frames still counts, which is how a browser driven by a script types into the game.

The Android app takes the same path from `TextField` on, with a bar that the client draws
(`client/text_bar.h`) where the page has its `<input>`, and Android's keyboard under it.

## From a phone on the same Wi-Fi

The game's own page plays from a computer on the same network, served from its web build, with
the stack up (`docker compose up -d`), whose gateway listens on 8090. The computer serves the page
on port 8000 with Python's own server.

```bash
cd build-web/bin && python3 -m http.server 8000 --bind 0.0.0.0
```

Then on the phone, open `http://<the computer's address>:8000/nanommo_client.html?gateway=ws://<the
computer's address>:8090`, with its address on the network, such as `192.168.1.20`. A page over
HTTP may open `ws://`. Without `?gateway=` it plays offline.

## When something goes wrong

| You see | Why | Do |
|---|---|---|
| Fingers press buttons, and the stick doesn't show | The page isn't in touch mode, as on a computer's browser | Add `?touch=1` to the address |
| A tap in a script's browser isn't seen | raylib's touch points are read once a frame, and a touch that lands and lifts between two frames is down for no frame at all | Hold each touch for 50 ms or more |
| The keyboard doesn't come up | The bar was focused outside the tap, as from a script, which a phone ignores | Tap the field |
| The HUD is under the notch | The page has no `viewport-fit=cover`, or no `#safe-area` | Build the page from `client/web/shell.html` |
| The page zooms in as the bar's focused | The bar's text is smaller than 16 pixels | Keep `#text-bar`'s font at 16 pixels |
