# 59. The Android client is the desktop client built with the NDK, in an APK made without Gradle

## Status

Accepted

## Context

Episodes 110 and 111 made the browser's client play on a phone, with touch controls
([0057](0057-phones-play-the-browsers-client-with-a-floating-stick-taps-and-an-attack-button.md))
and with a phone's layout and typing
([0058](0058-phones-lay-the-hud-out-in-landscape-and-type-through-the-pages-own-text-field.md)). A
page reaches the servers through the gateway over a WebSocket, with the world on that one stream,
since a page has no UDP, and it lives in a browser's tab, behind an address.

Episode 112 built the client as an Android app that opens from a phone's launcher, as the first
of the episodes that take it to the servers the way a computer's client goes.

## Decision

- **The same C++, built with the NDK.** `NANOMMO_CLIENT_ONLY` builds the client alone, and the
  `android` preset compiles it with the NDK's toolchain file and raylib's Android platform into
  `libmain.so`, which Android's own `NativeActivity` loads. Our `main` runs as it is, and what
  differs sits behind `__ANDROID__` in a few files and in `client/ports/android/`.
- **An APK without Gradle.** A CMake target runs `aapt2`, `zip`, `zipalign` and `apksigner` from the
  SDK's build tools, with a manifest that says `android:hasCode="false"`, and signs with Android's
  debug key.
- **Files by the same paths.** The content, the fonts, the translations and the models are the
  APK's assets, read through raylib's `fopen` by the paths a computer reads them by, with the
  settings in the folder Android gives the app.
- **OpenSSL from source, and our authority in the APK.** The build compiles a pinned release of
  OpenSSL with the NDK, because Android has none for apps to link, and the APK carries
  `tls/ca.crt`, since the client trusts our own authority alone
  ([0014](0014-tls-with-an-authority-of-our-own.md)). An APK packed without it plays offline.
- **Paths from the repository's top.** The compiler maps the building machine's folders out of the
  library with `-ffile-prefix-map`, since an APK is handed out.

## Alternatives considered

- Gradle with the Android Gradle Plugin and an activity in Java. It's the usual way, and it brings
  a second build system with its wrapper and its downloads for an app whose code is all C++. A
  store's bundle format asks for it, which brings it back with the release builds.
- The web build inside a WebView. It's the page's client again, through the gateway and without
  UDP, in a browser engine that varies from phone to phone.
- `GameActivity` from the Android Game Development Kit, which is newer than `NativeActivity`. It's
  a Java activity that arrives as a Gradle dependency.
- Android's own TLS and trust store over JNI. The client's TLS is OpenSSL's through asio, with our
  authority's certificate, and a second implementation would be one more thing to keep in step.

## Consequences

- The `protoc` and `android` presets give an APK of about 6.5 MB, which at this episode's end plays
  offline, laid out as on a computer.
- What Android keeps in Java, such as the launching intent, the keyboard and the window's insets,
  has to be reached from C++ over JNI, which the next episode takes up.
- CI builds the client for computers and for a browser, and the APK is built and run by hand.
- A web build now starts with `cmake --preset protoc` where it started with the release build,
  since the `web` preset runs that compiler too.
- The app has Android's default icon, a debug signature and one ABI, which wait for the release
  builds.
