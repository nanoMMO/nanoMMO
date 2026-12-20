# The client on Android

The client builds for Android with the NDK, as a native library in an APK packed and signed by the
SDK command-line tools without Gradle. It is the desktop and browser C++, with the touch controls,
layout and text bar of [Phones](phones.md), and it reaches the servers over TLS, TCP and UDP as the
desktop client does.

## What it takes

| Needs | |
|---|---|
| Android SDK command-line tools | `sdkmanager` fetches the NDK, build tools, a platform and adb |
| JDK 17 or newer, `java` and `keytool` on the `PATH` | `brew install openjdk` on macOS |
| CMake, Ninja, Perl, make | For the OpenSSL build |

```bash
sdkmanager "platform-tools" "build-tools;36.0.0" "platforms;android-36" "ndk;30.0.16248370"
export ANDROID_HOME=~/Library/Android/sdk
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/30.0.16248370
```

These versions were used on a Mac with OpenJDK 27. JDK 17 is the oldest that signed the APK, since
`sdkmanager` requires 17 and the build runs `apksigner` with
`-J-enable-native-access=ALL-UNNAMED`, an option JDK 11 rejects. Other build tools or platforms
are set with `-DNANOMMO_ANDROID_BUILD_TOOLS=` and `-DNANOMMO_ANDROID_TARGET=` at configure time.

## Build it

```bash
cmake --preset protoc && cmake --build --preset protoc
cmake --preset release && cmake --build build --target nanommo_pack
cmake --preset android
cmake --build --preset android
```

The `protoc` preset builds protobuf's compiler for the host in `build-protoc`, because a cross build
runs the compiler on the build machine, as the web build does ([The client in a browser](web.md)).
The `release` preset's `nanommo_pack` seals the content for the APK for the same reason, with the
key of the Android build.
The `android` preset cross-compiles the client and its libraries for `arm64-v8a` with the NDK
toolchain file in `build-android`, ending with `build-android/bin/nanommo.apk`.

| Piece | For Android |
|---|---|
| Client alone | `NANOMMO_CLIENT_ONLY`, on for Android and Emscripten, leaves out the servers, bots, tools and their libraries |
| raylib | Its Android platform on OpenGL ES 3.0, whose `android_main` runs our `main` on its own thread |
| OpenSSL | `cmake/openssl-android.cmake` builds the static libraries of 3.5.10 with the NDK, pinned by archive hash, because Android provides none for apps. Its version is bumped by hand, since `scripts/dependencies.py` reads `CMakeLists.txt` alone |
| rlImGui | `tools/patches/rlimgui-android-display.patch` takes the screen size from raylib's window, since raylib's Android platform reports a 0 by 0 monitor |
| The library | `libmain.so`, linked with the static C++ runtime, loaded by Android's `NativeActivity` by its manifest name |
| Paths | `-ffile-prefix-map` writes paths from the repository top (`client/sound/audio.cc` in a status trace), and OpenSSL is configured for `/usr/local`, keeping build machine folders out of the APK |

## What's in the APK

`client/ports/android/CMakeLists.txt` packs the APK in Gradle's steps with the SDK build tools.

| Tool | Does |
|---|---|
| `aapt2 compile` | Compiles the one resource, a theme that lets the game draw under the cutout. On Android 13 (the emulator), a landscape window otherwise keeps clear of the cutout behind a black band. Android 16 forces cutout mode `always` for apps targeting 36, which puts the window under the cutout whatever the theme |
| `aapt2 link` | Packs the manifest, theme and assets against the platform `android.jar` |
| `zip` | Adds `lib/arm64-v8a/libmain.so`, stripped of debug information (from a little over 105 MB to 14 MB), compressed in the APK |
| `zipalign` | Aligns stored files on four bytes, before signing |
| `apksigner` | Signs with the debug key, `~/.android/debug.keystore`, created at configure time if missing. The signature is in the v2 and v3 schemes, in an archive block that `unzip -l` omits, beside the three older JAR files under `META-INF`. `apksigner verify --verbose` reports v3 verified and false for the others |

The manifest (`client/ports/android/AndroidManifest.xml.in`) names `NativeActivity` with
`android:hasCode="false"`, since all code is in the library, and asks for the internet, OpenGL ES
3.0, landscape in both directions and Android 10 (API 29) or newer. The version name is the
project's, and the version code is major × 1,000,000 + minor × 1,000 + patch (113000 for 0.113.0).

- `NativeActivity.onCreate` sets `SOFT_INPUT_ADJUST_RESIZE` on its window (lines 136
  to 138 of `android/app/NativeActivity.java`, android-36.1 sources), after `Activity.attach` has
  applied the manifest's `android:windowSoftInputMode` (lines 9173 to 9175 of `Activity.java`),
  which it overrides. `adb shell dumpsys window windows` shows `sim={adjust=resize forwardNavigation}`
  with or without the attribute. Android keeps a `FLAG_FULLSCREEN` window at its size under
  resize mode, per the framework note on `SOFT_INPUT_ADJUST_RESIZE`, which leaves the keyboard over
  the game and the window frame at the full display.
- Predictive back is off (`android:enableOnBackInvokedCallback="false"`). Android 16 turns it
  on for apps targeting 36, and then Back and the edge swipe sent the player home with the process
  running and the key unseen. Off, both reach the game as `KEYCODE_BACK` on Android 16 and 13.
- A swipe from the edge lands as a finger that Android cancels once it reads the
  swipe as Back, and raylib counts the cancel as a lift, which would add a tap at the edge. Our
  handler in front of raylib's notes the cancel, and `Fingers::Cancel()` (`client/platform/touch.h`) forgets
  the fingers that are down, which keeps the bar open and the player in place.

The assets are the fonts and translations at their desktop paths, the content sealed in
`content.pack` ([The content pack](content.md#the-content-pack)), which the `release` preset's
`nanommo_pack` seals, and `tls/ca.crt` when the repository has one. The music and weather sound effects stay out, as in a browser, because
their licences forbid redistribution. The APK is about 6.5 MB.

The debug key suits an emulator and a phone in developer mode. A store needs a release key kept out
of the repository, which belongs with the release builds.

## On the emulator

```bash
sdkmanager "emulator" "system-images;android-33;google_apis;arm64-v8a"
avdmanager create avd -n nanommo -k "system-images;android-33;google_apis;arm64-v8a" -d pixel_6
emulator -avd nanommo -gpu host &
adb wait-for-device
adb install -r build-android/bin/nanommo.apk
adb shell am start -n com.nenuadrian.nanommo/android.app.NativeActivity --ez offline true
adb logcat -s nanommo
```

The desktop command-line arguments become launch intent extras (`client/platform/args.h`,
`client/ports/android/intent.h`).

| Extra | On a computer | Sets |
|---|---|---|
| `--es host <address>` | The first argument | The Server row until a login succeeds, after which the row starts with the last successful address. Without either, 10.0.2.2, the emulator's name for its host |
| `--es transport tcp` | The second argument, `tcp` | Worlds over TCP, for networks that block UDP |
| `--ez offline true` | `--offline` | A local world in the Meadows ([Offline](web.md#offline)) |

The client logs under the tag `nanommo` (`adb logcat -s nanommo`), and raylib under `raylib`.

`scripts/android-smoke.sh` installs the APK, starts it offline, waits for `in the Meadows` in the
log, starts it against the servers, and screenshots both. It runs by hand, since CI builds and
tests the client on Linux and Windows.

## The servers

On the emulator, `localhost` is the emulator and its host is 10.0.2.2, which the certificate, the
world and the APK have to agree on.

```bash
scripts/certificates.sh tls 10.0.2.2
NANOMMO_PUBLIC_HOST=10.0.2.2 docker compose up -d login server
cmake --build --preset android
adb install -r build-android/bin/nanommo.apk
adb shell am start -n com.nenuadrian.nanommo/android.app.NativeActivity
```

- `scripts/certificates.sh tls 10.0.2.2` adds the dialled address to the server certificate,
  signed by the same authority.
- The login server hands out the address a world registers as its own, `localhost` unless
  `NANOMMO_PUBLIC_HOST` is set.
- The APK carries the authority's `ca.crt` when the repository has one, trusted through OpenSSL
  ahead of an authority the player trusted ([decision 14](decisions/0014-tls-with-an-authority-of-our-own.md)),
  bypassing Android's trust store and network security config. `ca.key` and the server key stay in
  `tls`. The APK is repacked on each build with the current certificate, and since each clone has
  its own authority, an APK plays on the stack it was built beside.
- An APK built without `tls/ca.crt` warns at build time, and at its first login shows the
  fingerprint of the authority the server sent, with Trust, as a downloaded client does
  ([decision 63](decisions/0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md)),
  saving it in the app folder.
- The servers must match the APK's major and minor version, which the login server checks.

A phone in developer mode takes the same APK over USB and reaches the servers at the computer's
Wi-Fi address, which goes on the certificate, in `NANOMMO_PUBLIC_HOST` and in `--es host`, as
[Phones](phones.md#from-a-phone-on-the-same-wi-fi) does for a browser. The app has run on the
emulator, on arm64 images of Android 13 and 16.

## What's different on Android

| | On a computer | On Android |
|---|---|---|
| The program | An executable with `main` | `libmain.so`, loaded by `NativeActivity`, with raylib's `android_main` calling our `main` |
| Arguments | The command line | Launch intent extras |
| The log | Standard output and error | Android's log, via `client/ports/android/log.h` |
| Drawing | OpenGL 3.3, GLSL 3.30 | OpenGL ES 3.0, GLSL ES 3.00 via `LoadGlsl`, as in a browser |
| The window | 1280 by 720, resizable | The whole display in pixels, 2400 by 1080 on a Pixel 6 |
| Sizes | A point is a pixel | `PixelsPerPoint()` is display density over 160 (2.625 on a Pixel 6), scaling the interface, touch controls and tap/drag distances |
| Files | Beside the program | APK assets at the same paths, which raylib's `fopen` reads for relative paths. `AppFolder()` is empty and `Readable()` asks `fopen` (`client/platform/files.h`) |
| The settings | The user settings folder | `files/settings.txtpb` in the app folder |
| Input | Keys and mouse | Fingers, with touch controls and the phone layout from the start |
| Typing | The keyboard | A bar at the top (`client/platform/text_bar.h`) opened by a tap on a field, with Android's keyboard shown through `InputMethodManager` over JNI. Our handler in front of raylib's maps keys to characters with `KeyCharacterMap` (`client/ports/android/keyboard.h`) |
| Escape | The Escape key | Back, which hides the keyboard, then closes the bar, then acts as Escape |
| The safe area | The whole window | The display inside Android's insets (cutout and visible bars), reread once a second because Android reports little when a phone turns end over end (`client/ports/android/insets.h`) |
| A texture read back | In its own format | As RGBA bytes, as in a browser (`FBO_READ_TEXTURE_AS_RGBA`) |
| Music and weather sound effects | In `client/assets` when present | Left out, with weather sounds synthesised |

The servers, the protocol and the offline world are the same as on a computer.

## What it leaves for later

- The bar reads keys, and text a keyboard sends as text (ș, ț, emoji, swiped words) doesn't reach
  it yet.
- Android's gesture bar stays along the bottom edge, with the layout clear of it. Hiding it takes a
  call to the window insets controller.
- The app has Android's default icon and a debug signature, and an APK holds one ABI. `arm64-v8a`
  has run on the emulator. In a new `build-android`, `cmake --preset android -DANDROID_ABI=x86_64`
  builds an x86_64 APK, which hasn't been run.
- The smoke script stands in for CI, which builds and tests the client on Linux and Windows.

## When something goes wrong

| You see | Why | Do |
|---|---|---|
| `This build runs protoc from NANOMMO_HOST_PROTOC` | `build-protoc` has no `protoc` yet | Build the `protoc` preset first |
| `This build seals its content with NANOMMO_HOST_PACKER` | `build/bin` has no `nanommo_pack` yet | Build `nanommo_pack` with the `release` preset first |
| CMake can't find `/build/cmake/android.toolchain.cmake` | `ANDROID_NDK_HOME` isn't set | Export it, then configure again |
| `The APK takes the SDK's build tools` | `ANDROID_HOME` isn't set, or the SDK lacks those build tools or that platform | Export it, or fetch them with `sdkmanager` |
| `Unrecognized option: --enable-native-access=ALL-UNNAMED` | `java` on the `PATH` is older than 17 | Put JDK 17 or newer first on the `PATH`, then build again |
| `INSTALL_FAILED_UPDATE_INCOMPATIBLE` | The installed APK was signed with another computer's debug key | `adb uninstall com.nenuadrian.nanommo`, then install |
| `INSTALL_FAILED_NO_MATCHING_ABIS` | An x86_64 emulator, or a 32-bit phone | Use an arm64 image, or build x86_64 as above (untested) |
| The app closes as it opens | The log says why | `adb logcat -s nanommo`, and `adb logcat -b crash` for a crash |
| `nanommo_apk: no tls/ca.crt, so this APK learns the authority of a server its player trusts` | The repository has no certificates yet | Compare the first-login fingerprint with the one `scripts/certificates.sh tls 10.0.2.2` prints, or make the certificates, then build and install again |
| Logging in fails over the server certificate | The APK has another authority's `ca.crt`, or the certificate doesn't name the address | `scripts/certificates.sh tls <address>`, build, install, restart the servers |
| A world says it's at `localhost` | Its server started without `NANOMMO_PUBLIC_HOST` | Start it with `NANOMMO_PUBLIC_HOST=10.0.2.2` |
| The login server rejects the client version | The servers were built from another version | Build the servers from this one |
| `adb shell input tap` is sometimes missed | The tap lands and lifts within one frame, and raylib reads the screen once a frame | `adb shell input swipe X Y X Y 100`, which holds for 100 ms |
| `couldn't load music/background.mp3` in the log | The music isn't in the APK | The game plays without it |
