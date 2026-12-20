# 61. The iPhone app is the browser's client in a WKWebView, from a scheme of the app's own

## Status

Accepted

## Context

Episodes 110 and 111 had the browser's client play on a phone
([0057](0057-phones-play-the-browsers-client-with-a-floating-stick-taps-and-an-attack-button.md),
[0058](0058-phones-lay-the-hud-out-in-landscape-and-type-through-the-pages-own-text-field.md)), and
episodes 112 and 113 built the desktop client as an Android app
([0059](0059-the-android-client-is-the-desktop-client-built-with-the-ndk-in-an-apk-made-without-gradle.md),
[0060](0060-on-android-text-fields-type-through-a-bar-the-client-draws-with-the-keyboard-asked-for-over-jni.md)).
On an iPhone the client was a page in Safari, with Safari's bars round it and its sound waiting for
the first tap. Episode 114 made an app of it on a Mac with Xcode 27.2, and ran it on the iOS 27.2
simulator.

## Decision

- **The web build in a `WKWebView`.** `client/ports/ios/App.swift` has one scene, with a window whose view
  controller is a web view over the whole screen, on its side. The page, its module and its data are
  the web build's, so the client's C++ is the build that a browser plays.
- **No Xcode project.** `client/ports/ios/build.sh` compiles the Swift with `xcrun -sdk iphonesimulator
  swiftc`, makes `Nanommo.app` by hand from the program, `client/ports/ios/Info.plist.in` and the web
  build's four files, and signs it ad hoc, which is what the simulator asks for.
- **A scheme of the app's own.** A `WKURLSchemeHandler` serves the app's `web/` folder at
  `nanommo://game/`, with the type of each file, `application/wasm` for the module. A page loaded by a
  file URL stopped at its loading line, as WebKit fetched neither its module nor its data.
- **The gateway from the launch arguments.** `-gateway ws://localhost:8090` goes in the page's
  address as `?gateway=`, which the page reads as it does in a browser, and App Transport Security's
  `NSAllowsLocalNetworking` lets the page reach a gateway on the local network without TLS.
- **The page's edges as in Safari.** The web view's scroll view leaves the page uninset, still and
  unzoomed, so it covers the screen as `viewport-fit=cover` asks, and the safe area comes from
  `env()`, which the client reads once a second as well as when the screen changes size, since the
  web view hands it over a moment after the page starts. The web view becomes the first responder as
  the page loads, so a tap on a field brings the keyboard, and the sound plays without a tap. The
  page's console goes to the app's standard output, and the page is inspectable.

## Alternatives considered

- A native port, the desktop client built for iOS as Android's is. The arc's plan took the web
  build, which already played on an iPhone, and leaves one client to build for browsers and the app.
- An Xcode project built with `xcodebuild -sdk iphonesimulator CODE_SIGNING_ALLOWED=NO`. It opens in
  Xcode and would start a phone's build, and its `project.pbxproj` is hundreds of generated lines.
- A Swift package, which can't make an iOS app's bundle from the command line, as an app
  playground's `.iOSApplication` product belongs to Xcode and Swift Playgrounds.
- The page from a file URL, with `loadFileURL(_:allowingReadAccessTo:)`. It stopped at its loading
  line.

## Consequences

- On the simulator the app plays offline in the Meadows and logs in through the gateway, with the
  HUD inside the safe area, the keyboard for the text bar, and the sound from the start.
- A change to the page or to the client's C++ reaches the app with the next web build.
- `client/ports/ios/smoke.sh` checks the app by hand on a simulator, as it needs a Mac with Xcode.
- A phone takes a team, a provisioning profile and a reason for reaching the local network, which
  this episode leaves for later.
- On the simulator a swipe up from the bottom edge goes home at once. Deferring the system's edge
  gestures didn't hold it back there, so the app leaves them to iOS.
