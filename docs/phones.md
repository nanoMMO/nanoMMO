# Phones

The client in a browser ([The client in a browser](web.md)) plays on a phone too. It has touch
controls, a layout for a phone held on its side, and a text bar of the page's own for typing. The
same C++ draws the game on a computer and on a phone, and a few places ask `TouchScreen()` which one
it's on. The Android app has the same controls and layout, with a text bar that the client draws
([The client on Android](android.md)), and the iPhone app plays the same page, in a web view that
covers the screen, which has a part of its own below.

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
`#safe-area`, whose padding is CSS's `env(safe-area-inset-*)`, and the client reads it at the start,
each time the screen changes size, as when a phone turns, and once a second, since the iPhone app's
web view hands the page its insets a moment after it starts. In the Android app the safe area comes
from Android's insets (`client/android/insets.h`).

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
(`client/text_bar.h`) where the page has its `<input>`, and Android's keyboard under it. The iPhone
app has the page's own bar.

## From a phone on the same Wi-Fi

The game's own page plays from a computer on the same network, served from its web build, with
the stack up (`docker compose up -d`), whose gateway listens on 8090. The computer serves the page
on port 8000 with Python's own server.

```bash
cd build-web/bin && python3 -m http.server 8000 --bind 0.0.0.0
```

Then on the phone, open `http://<the computer's address>:8000/nanommo_client.html?gateway=ws://<the
computer's address>:8090`, with its address on the network, such as `192.168.1.20`. A page over
HTTP may open `ws://`, which carries the password as plain text, as the login screen says beside the
Server label. Without `?gateway=` it plays offline. The login screen's Server row starts
with the gateway, which the phone's keyboard can change, and on a phone on its side the login's
panel sits under the game's name at the bottom of the screen, with its rows closer together, which
keeps the Server row and Play offline on the screen.

The [release zip](web.md#the-release-zip) has an `index.html` that fills in the gateway, which lets
`http://<the computer's address>:8000` open the game with the gateway on the same computer.

## The iPhone app

The iPhone app is the page in a `WKWebView` over the whole screen, built and signed from the command
line without an Xcode project ([decision 61](decisions/0061-the-iphone-app-is-the-browsers-client-in-a-wkwebview-from-a-scheme-of-the-apps-own.md)).
It's the web build's four files with about 150 lines of Swift round them, in `client/ios/`, and it
has run on the simulator.

### What it takes

It takes a Mac with Xcode, whose licence has been accepted (`sudo xcodebuild -license accept`), and
an iOS runtime for the simulator, which Xcode fetches.

```bash
xcodebuild -downloadPlatform iOS -architectureVariant arm64
xcrun simctl runtime list
```

It was built with Xcode 27.2 and Swift 6.4.2 and run on the iOS 27.2 runtime, which came to 8.3 GB
to download and takes 7.7 GB once it's in. The web build can be made on another computer, as in
[The client in a browser](web.md), and its `bin` folder copied to the Mac, which then needs no
Emscripten.

### Build it

```bash
cmake --preset protoc && cmake --build --preset protoc
emcmake cmake --preset web && cmake --build --preset web
client/ios/build.sh build-web/bin
```

`client/ios/build.sh` compiles `client/ios/App.swift` with `xcrun -sdk iphonesimulator swiftc`, in
Swift 6's language mode, for arm64 and iOS 17 or newer. It makes `build-ios/Nanommo.app` by hand,
a folder with the program, an `Info.plist` filled in from `client/ios/Info.plist.in` with the
version from `CMakeLists.txt`, and the web build's four files in `web/`. Then it signs the folder ad
hoc with `codesign --force --sign -`, which is the signature the simulator asks for. The app comes
to 6.5 MB, of which the program is 116 KB.

The `Info.plist` holds the phone on its side, whichever way round, and has an empty
`UILaunchScreen`, without which iOS would run the app at an old phone's size, and a scene manifest
for UIKit's scenes, which the app uses.

### On the simulator

```bash
phone=$(xcrun simctl create nanommo "iPhone 17 Pro Max" com.apple.CoreSimulator.SimRuntime.iOS-27-2)
xcrun simctl bootstatus "$phone" -b
xcrun simctl install booted build-ios/Nanommo.app
xcrun simctl launch --console booted com.nenuadrian.nanommo
```

`--console` shows the page's `console.log` and `console.warn` lines, which carry the client's own,
since a script that the app adds at the page's start hands them to the Swift, which prints them.
Without a gateway the page plays offline, and `in the Meadows` shows once it's there. The web view
is inspectable, so Safari's Web Inspector attaches to the page from its Develop menu.

`client/ios/smoke.sh` installs the app, starts it offline and waits for `in the Meadows`, starts it
again towards the gateway, and saves a screenshot of both. It's run by hand, as an iPhone app needs
a Mac with Xcode, and CI builds in Docker on Linux.

### The gateway

The app loads its page from `nanommo://game/nanommo_client.html`, which a scheme handler of its own
(`GameFiles`, in `App.swift`) serves from the app's `web/` folder, and a launch argument puts a
gateway in the page's address.

```bash
docker compose up -d login server gateway
xcrun simctl launch --console booted com.nenuadrian.nanommo -gateway ws://localhost:8090
```

iOS keeps a `-gateway <address>` pair of launch arguments in the app's defaults, where `App.swift`
reads it. The simulator shares its Mac's network, so `localhost` is the Mac, and with the stack on
another computer, `ssh -R 8090:localhost:8090 <the Mac>` from that computer carries the gateway's
port across. The servers have to come from the same version as the app, since the login server lets
in a client of its own major and minor version.

A page from the app's own scheme has an origin of its own and isn't a secure context, so it may
open `ws://`, and App Transport Security's `NSAllowsLocalNetworking` lets it reach a gateway on the
local network without TLS, at a name such as `mac.local` or at an address. The simulator reached
`localhost` without it.

### What's different in the app

| | In Safari | In the app |
|---|---|---|
| The page | From a web server, at its address | From the app's `web/` folder, at `nanommo://game/` |
| The gateway | `?gateway=` in the address | `-gateway` at launch, which the app puts in the address |
| The screen | Safari's bars round the page, and a card asking for the phone on its side | The whole screen, always on its side, without a status bar, and the home indicator hides |
| The sound | From the first tap | From the start, as `mediaTypesRequiringUserActionForPlayback` is empty |
| The console | Safari's Web Inspector | The app's standard output, which `simctl launch --console` shows, and the Web Inspector |
| The safe area | `env(safe-area-inset-*)` from the first frame | The same, a moment after the page starts |
| The keyboard | Comes for the bar, focused inside the tap | The same, as the web view becomes the first responder when the page loads |

The simulator showed where an app differs from Safari, and `App.swift` deals with it. A page loaded by a file URL stops
at its loading line, as WebKit fetches neither its module nor its data, and the console says both
fetches of the wasm failed, which is why the app serves the page from a scheme of its own. A web view's scroll view
insets its page by the safe area, which laid the page out smaller than the screen, with black bars at
its side and bottom and the HUD inset twice, and the app turns that inset, scrolling and bouncing
off. The game's touch handlers keep a tap on the canvas from WebKit, which then doesn't make the web
view the first responder, and iOS brings a keyboard up for the first responder, so the bar opened
without one until the player tapped the bar. The web view takes that role as the page loads, as
Safari's does.

### On a phone

The app has run on the simulator alone. A phone takes a build for `iphoneos`, with
`-target arm64-apple-ios17.0`, signed by a team of an Apple developer account and a provisioning
profile that names the app, which a free account's personal team gives for seven days, and
installed with `xcrun devicectl device install app`. It reaches a gateway at the Mac's address on
the Wi-Fi, such as `ws://mac.local:8090`, which `NSAllowsLocalNetworking` allows, and iOS asks the
player before an app reaches the local network, with the reason the `Info.plist` gives in
`NSLocalNetworkUsageDescription`. That part hasn't been tried here.

### What it leaves for later

- A phone, with a team, a profile and a reason for the local network.
- The app's icon, which is iOS's blank one for now.
- A swipe up from the bottom edge goes to the home screen at once. Deferring the system's edge
  gestures didn't hold it back on the simulator, and a phone is the place to try it again.

## When something goes wrong

| You see | Why | Do |
|---|---|---|
| Fingers press buttons, and the stick doesn't show | The page isn't in touch mode, as on a computer's browser | Add `?touch=1` to the address |
| A tap in a script's browser isn't seen | raylib's touch points are read once a frame, and a touch that lands and lifts between two frames is down for no frame at all | Hold each touch for 50 ms or more |
| The keyboard doesn't come up | The bar was focused outside the tap, as from a script, which a phone ignores | Tap the field |
| The HUD is under the notch | The page has no `viewport-fit=cover`, or no `#safe-area` | Build the page from `client/web/shell.html` |
| The page zooms in as the bar's focused | The bar's text is smaller than 16 pixels | Keep `#text-bar`'s font at 16 pixels |
| `ios build: ... has no nanommo_client.wasm` | The web build hasn't been made | `cmake --build --preset web`, or copy its `bin` folder from another computer |
| `xcrun simctl runtime list` lists no iOS runtime | Xcode hasn't fetched one yet | `xcodebuild -downloadPlatform iOS -architectureVariant arm64` |
| The app stops at `Loading…` | The page came by a file URL, or a file is missing from `web/` | Build with `client/ios/build.sh`, which puts the four files in `web/` for the scheme handler |
| `couldn't reach the gateway` on the app's login screen | The gateway isn't up on the simulator's Mac, or the tunnel to it is down | `docker compose up -d gateway`, and `ssh -R 8090:localhost:8090 <the Mac>` from the stack's computer |
| On the simulator, the bar opens with a strip in place of the keyboard | The Mac's keyboard has typed into the simulator, which iOS takes for a keyboard of the phone's own | Type on the Mac's keyboard, which the bar takes |
| `couldn't load /music/background.mp3` in the console | The music isn't in the web build | The game plays without it |
