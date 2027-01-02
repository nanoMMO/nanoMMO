# Phones

The browser client ([The client in a browser](web.md)) plays on a phone with touch controls, a
landscape layout and a text bar in the page. The C++ is shared, and a few places branch on
`TouchScreen()`. The Android app ([The client on Android](android.md)) has the same controls and
layout with a text bar drawn by the client, and the iPhone app runs the page in a full-screen web
view.

## Telling a phone

`TouchScreen()` (`client/platform/device.h`) is false for the desktop client. A setting for it is not
implemented yet.

| In a page | Touch controls |
|---|---|
| `?touch=1` | On |
| `?touch=0` | Off |
| Neither, and CSS `(pointer: coarse)` matches | On |
| Neither, from the first touch on the screen (a touchscreen laptop) | On |

## Fingers

A page reports the first finger alone to the GUI, as the mouse, and raylib maps a second finger to
the right button. The client therefore tracks fingers by id from raylib's touch points (`Fingers`,
`client/platform/touch.h`). A finger belongs to the first of window, touch control, stick zone or world that
it lands on, until it lifts, which lets a thumb slide off the stick and keep walking, and lets the
stick and a skill act together.

| Gesture | Rule | Constant |
|---|---|---|
| Tap | A world finger lifting within 0.3 s and 12 points of where it landed | `kTapSeconds`, `kStill` |
| Drag | A world finger gone further, turning the camera at 0.005 rad per point, as a right-button drag does | |
| Pinch | Two world fingers, zooming by the ratio of their spread | |
| Long press | A finger held still on a window for 0.5 s, a right click | `kLongPress` |

- The stick base floats to where the thumb landed, in the left 40% of the screen below the top
  quarter, and the knob reaches 56 points (`kStickReach`). It is still within 12% of that, walks
  at full length past it whatever the angle, and runs past 75%. The server accepts a length up to
  one, but the animator gaits and the client prediction have two speeds.
- Touch controls are sized in screen points (CSS pixels in a page), independent of the interface
  scale. A skill disc is 52 across and the attack button 72, above Apple's guideline of 44.
- The disc over the attack button jumps, higher while it is held ([Jumping](movement.md#jumping)), and the
  one left of it dashes the way the stick leads ([Dashing](movement.md#dashing)). The others round it are the
  page button and five skills a page, without Strike, which the attack button has. Beyond them is the
  [healing potion](items.md#potions) at hand with the count (`kDrinkButton`), as long as the bag has one.
- While the player swims or flies, two discs with arrows replace the attack button and the skills. The one where
  the dash button is goes down and the one where the jump button is goes up (`kDiveButton`, `kRiseButton`), for as
  long as they are held.
- The GUI keeps the first finger as the mouse, for windows, sliders and bag drags. Before rlImGui
  passes it on, the client marks ImGui's mouse as a touch screen (no hover before a press), with a
  12-point drag threshold and a double tap allowed 24 points from the first. After a lift the mouse
  moves off the screen, which clears tooltips.

## A phone's layout

A phone is played in landscape, and held upright it shows a card asking to turn it while the game
runs behind.

At phone height the interface is at the smallest scale, 0.75, where the menu's tabs fit but the top
and bottom rows of the desktop HUD are wider than the screen. `LayOut`
(`client/ui/layout.h`) places each piece from the screen size, safe area, interface scale and
`TouchScreen()`.

| Piece | On a computer | On a phone |
|---|---|---|
| Announcements | Top left | Top left, over the party |
| Your health | Over the hotbar | At the foot, between the thumbs |
| Chat | Open, bottom left | Closed, as a button beside the other two, opening at the left in place of the party and the quest |
| Bag and menu | By their keys | Two buttons beside the minimap |
| Quests | Under the minimap | The first one, at the left, while the chat is closed |
| Compass | Top middle, in a land without a map | Top middle, in a land without a map |
| Target frame, boss bar | Top middle | Top middle |
| Party | At the left, in rows | At the left, a cloak each |
| Campus Martius board | Under the target frame | Top middle |
| Minimap | Top right, 220 points across | Top right, 112 points across |
| Skills | Along the bottom | Round the attack button |
| Stick | | Bottom left |

`layout_test.cc` lays out an iPhone SE, iPhone 16, Android Medium Phone and iPhone 16 Plus, and
checks that pieces don't overlap and stay inside the safe area, and does the same for computers from
720p to an ultrawide.

### Safe areas

The canvas goes under the notch, corners and home bar (`viewport-fit=cover`), and the HUD keeps
clear of them by the safe area (`client/ui/safe_area.h`). The client reads it from the padding of a
probe, `#safe-area`, set to `env(safe-area-inset-*)`, at start-up, on resize and once a second,
because the iPhone web view delivers insets a moment after the page starts. The Android app reads
Android's insets (`client/ports/android/insets.h`).

The canvas has `touch-action: none`, page zoom is off, and the keyboard overlays the game
(`interactive-widget=overlays-content`), which keeps the HUD in place while typing.

## Typing

A phone opens a keyboard for a focus made inside the user's tap, and a focus from C++ a frame later
opens none. On a touch screen the seven text fields go through `TextField`
(`client/platform/text_field.h`), whose ImGui field displays the text without taking keys and sends the page
the field position, password flag, hint and text per frame.

The page side, `client/ports/web/library_nanommo.js` (an Emscripten library), behaves as follows.

- A `touchend` listener on the canvas finds the field under the lifting finger and focuses the page
  text bar within that event, at the top of the screen above the keyboard, with the field text, hint
  and type.
- The bar font is 16 pixels, which stops a phone zooming in.
- Edits go back to the field, Enter or Done ends editing, and game keys stop while the bar is open.
- Text arrives through page events, and a key pressed and released between two frames still counts,
  which lets a scripted browser type.

The Android app follows the same path from `TextField` on, with `client/platform/text_bar.h` in place of
the page `<input>`. The iPhone app uses the page bar.

## From a phone on the same Wi-Fi

With the stack up (`docker compose up -d`, gateway on 8090), the computer serves the web build on
port 8000.

```bash
cd build-web/bin && python3 -m http.server 8000 --bind 0.0.0.0
```

The phone opens `http://<the computer's address>:8000/nanommo_client.html?gateway=ws://<the
computer's address>:8090`, with a LAN address such as `192.168.1.20`. Over HTTP the page may use
`ws://`, which sends the password in plain text, as the login screen warns. Without `?gateway=` it
starts with the gateway it was built for, and `?offline=1` plays offline. The Server field, under the link, starts with the gateway and is editable. In
landscape the login sets the rows closer to fit a low screen, and in portrait it has the lower half
of the screen, under the town.

The [release zip](web.md#the-release-zip) has an `index.html` that fills in the gateway, which lets
`http://<the computer's address>:8000` open the game against the gateway on the same computer.

## The iPhone app

The iPhone app is the page in a full-screen `WKWebView`, built and signed from the command line
without an Xcode project ([decision 61](decisions/0061-the-iphone-app-is-the-browsers-client-in-a-wkwebview-from-a-scheme-of-the-apps-own.md)).
It is the four web build files plus about 150 lines of Swift in `client/ports/ios/`, and it has run on
the simulator.

### What it takes

It needs a Mac with Xcode, the licence accepted (`sudo xcodebuild -license accept`), and an iOS
simulator runtime.

```bash
xcodebuild -downloadPlatform iOS -architectureVariant arm64
xcrun simctl runtime list
```

It was tested with Xcode 27.2, Swift 6.4.2 and the iOS 27.2 runtime (8.3 GB download, 7.7 GB
installed). The web build can come from another computer ([The client in a browser](web.md)), with
the `bin` folder copied to the Mac, which then needs no Emscripten.

### Build it

```bash
cmake --preset protoc && cmake --build --preset protoc
emcmake cmake --preset web && cmake --build --preset web
client/ports/ios/build.sh build-web/bin
```

`client/ports/ios/build.sh` compiles `client/ports/ios/App.swift` with `xcrun -sdk iphonesimulator swiftc`
(Swift 6 language mode, arm64, iOS 17+), assembles `build-ios/Nanommo.app` by hand, and signs it ad
hoc with `codesign --force --sign -`, as the simulator requires. The bundle holds the program, an
`Info.plist` from `client/ports/ios/Info.plist.in` with the version from `CMakeLists.txt`, and the web
files in `web/`. It is 6.5 MB, of which the program is 116 KB.

The `Info.plist` locks both landscape directions, declares UIKit scenes, and has an empty
`UILaunchScreen`, without which iOS runs the app at an old phone size.

### On the simulator

```bash
phone=$(xcrun simctl create nanommo "iPhone 17 Pro Max" com.apple.CoreSimulator.SimRuntime.iOS-27-2)
xcrun simctl bootstatus "$phone" -b
xcrun simctl install booted build-ios/Nanommo.app
xcrun simctl launch --console booted com.nenuadrian.nanommo
```

`--console` prints the page's `console.log` and `console.warn`, which a script injected at page
start forwards to Swift, and these carry the client log. Offline, the page logs `in the Meadows`
once loaded. Safari's Web Inspector attaches to the web view from the Develop menu.

`client/ports/ios/smoke.sh` installs the app, starts it with `-offline YES` and waits for `in the Meadows`, starts it
against the gateway, and screenshots both. It runs by hand, since it needs a Mac with Xcode and CI
builds in Docker on Linux.

### The gateway

The app loads `nanommo://game/nanommo_client.html`, served from the `web/` folder in the app by the scheme
handler (`GameFiles`, in `App.swift`), and a launch argument puts the gateway in the address.

```bash
docker compose up -d login server gateway
xcrun simctl launch --console booted com.nenuadrian.nanommo -gateway ws://localhost:8090
```

- iOS stores the `-gateway <address>` launch arguments in the app defaults, where `App.swift` reads
  them.
- The simulator shares the Mac network, making `localhost` the Mac. For a stack on another computer,
  `ssh -R 8090:localhost:8090 <the Mac>` from there forwards the port.
- The servers must match the app's major and minor version, which the login server checks.
- The app scheme gives the page a separate origin outside a secure context, which permits `ws://`.
  `NSAllowsLocalNetworking` allows a LAN gateway without TLS, by name (`mac.local`) or address. The
  simulator reached `localhost` without it.

### What's different in the app

| | In Safari | In the app |
|---|---|---|
| The page | From a web server | From `web/`, at `nanommo://game/` |
| The gateway | `?gateway=` in the address | `-gateway` at launch, put in the address |
| The screen | Safari's bars, and a card asking for landscape | Full screen, landscape, status bar and home indicator hidden |
| The sound | From the first tap | From the start (`mediaTypesRequiringUserActionForPlayback` empty) |
| The console | Web Inspector | Standard output via `simctl launch --console`, and Web Inspector |
| The safe area | `env(safe-area-inset-*)` from the first frame | The same, a moment after start |
| The keyboard | For the bar, focused inside the tap | The same, as the web view becomes first responder on load |

`App.swift` handles three differences found on the simulator.

| Problem | Cause | Fix |
|---|---|---|
| A page from a file URL stops at the loading line, both wasm fetches failing | WebKit fetches neither module nor data from a file URL | Serve the page from the app scheme |
| Black bars at the side and bottom, HUD inset twice | The web view scroll view insets the page by the safe area | Turn off that inset, scrolling and bouncing |
| The bar opens without a keyboard until tapped | The game's touch handlers keep the tap from WebKit, which then doesn't make the web view first responder, and iOS shows the keyboard for the first responder | Make the web view first responder on load, as Safari does |

### On a phone

This part is untested, as the app has run on the simulator alone. A phone needs an `iphoneos` build
with `-target arm64-apple-ios17.0`, signed by an Apple developer team with a provisioning profile
naming the app (a free personal team gives one for seven days), installed with
`xcrun devicectl device install app`. It reaches a gateway at the Mac's Wi-Fi address, such as
`ws://mac.local:8090`, under `NSAllowsLocalNetworking`, and iOS asks the player before the app uses
the local network, giving the reason in `NSLocalNetworkUsageDescription`.

### What it leaves for later

- A phone, with a team, a profile and a local network reason.
- An app icon, in place of iOS's blank default.
- A swipe up from the bottom edge goes straight home. Deferring system edge gestures didn't stop it
  on the simulator and needs retrying on a phone.

## When something goes wrong

| You see | Why | Do |
|---|---|---|
| Fingers press buttons, and the stick doesn't show | The page isn't in touch mode | Add `?touch=1` |
| A tap in a scripted browser isn't seen | raylib reads touches once a frame, and a touch that lands and lifts between frames is missed | Hold touches for 50 ms or more |
| The keyboard doesn't come up | The bar was focused outside a tap, as from a script | Tap the field |
| The HUD is under the notch | The page lacks `viewport-fit=cover` or `#safe-area` | Build the page from `client/ports/web/shell.html` |
| The page zooms in as the bar is focused | The bar text is under 16 pixels | Keep `#text-bar`'s font at 16 pixels |
| `ios build: ... has no nanommo_client.wasm` | The web build hasn't been made | `cmake --build --preset web`, or copy the `bin` folder |
| `xcrun simctl runtime list` lists no iOS runtime | Xcode hasn't fetched one | `xcodebuild -downloadPlatform iOS -architectureVariant arm64` |
| The app stops at `Loading…` | The page came by a file URL, or a file is missing from `web/` | Build with `client/ports/ios/build.sh` |
| `couldn't reach the gateway` in the app | The gateway or the tunnel to the Mac is down | `docker compose up -d gateway`, and `ssh -R 8090:localhost:8090 <the Mac>` from the stack's computer |
| On the simulator, the bar opens with a strip in place of the keyboard | The Mac keyboard typed into the simulator, which iOS takes for a hardware keyboard | Type on the Mac keyboard |
