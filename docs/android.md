# The client on Android

The client builds for Android with the NDK, as a native library in an APK that the SDK's
command-line tools pack and sign, without Gradle. It's the C++ that runs on a computer and in a
browser, with the touch controls, the layout and the text bar that [Phones](phones.md) describes,
and it reaches the servers as a computer's client does, over TLS, TCP and UDP.

## What it takes

It takes the Android SDK's command-line tools with a JDK of version 17 or newer to run them
(`brew install openjdk` on macOS), whose `java` and `keytool` are on the `PATH`, together with
CMake, Ninja, Perl and make, which the build of OpenSSL runs. `sdkmanager` fetches the NDK, the
build tools, a platform to pack against and adb, and the build finds them by two variables.

```bash
sdkmanager "platform-tools" "build-tools;36.0.0" "platforms;android-36" "ndk;30.0.16248370"
export ANDROID_HOME=~/Library/Android/sdk
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/30.0.16248370
```

Those are the versions it was built with, on a Mac, with OpenJDK 27 as the JDK. JDK 17 is the
oldest that signed the APK here, since `sdkmanager` asks for 17 and the build runs `apksigner` with
`-J-enable-native-access=ALL-UNNAMED`, which hands Java an option that JDK 11 stops at as
unrecognised. Other build tools or another platform go in as `-DNANOMMO_ANDROID_BUILD_TOOLS=` and
`-DNANOMMO_ANDROID_TARGET=` when configuring.

## Build it

```bash
cmake --preset protoc && cmake --build --preset protoc
cmake --preset android
cmake --build --preset android
```

The `protoc` preset builds protobuf's compiler for this computer in `build-protoc`, since a build
for another machine still runs the compiler on the one it's built on, and the web build runs the
same one ([The client in a browser](web.md)). The `android` preset then compiles the client and its
libraries for `arm64-v8a` with the NDK's toolchain file in `build-android`, and its build ends with
`build-android/bin/nanommo.apk`.

| Piece | How it's built for Android |
|---|---|
| The client alone | `NANOMMO_CLIENT_ONLY`, which is on for Android and for Emscripten, leaves the servers, the bots, the tools and their libraries out of the build |
| raylib | Its Android platform on OpenGL ES 3.0, whose `android_main` runs our `main` on a thread of its own |
| OpenSSL | `cmake/openssl-android.cmake` builds the two static libraries of 3.5.10 with the NDK, pinned by the archive's hash, because Android has none for apps to link. This version is moved by hand, since `scripts/dependencies.py` reads `CMakeLists.txt` alone |
| rlImGui | Patched by `tools/patches/rlimgui-android-display.patch` to take the screen's size from raylib's window, since raylib's Android platform gives a monitor of 0 by 0 |
| The library | `libmain.so`, linked with the static C++ runtime, which Android's `NativeActivity` loads by its name in the manifest |
| Paths | `-ffile-prefix-map` has the compiler write paths from the repository's top, such as `client/audio.cc` in a status's trace, and OpenSSL is configured for `/usr/local`, which keeps the folders of the machine that built it out of the APK |

## What's in the APK

`client/android/CMakeLists.txt` makes the APK in the steps Gradle would run, with the tools in the
SDK's build tools.

| Tool | What it does here |
|---|---|
| `aapt2 compile` | Compiles the one resource, a theme that lets the game draw under a phone's cutout. On the Android 13 that the emulator runs, a window on its side keeps clear of the cutout by default, with a black band where the world would be. Android 16 sets the cutout mode to `always` for this app, which targets 36, whatever the theme says, and there the window goes under the cutout either way |
| `aapt2 link` | Packs the manifest, the theme and the assets against the platform's `android.jar` |
| `zip` | Adds `lib/arm64-v8a/libmain.so`, stripped of the debugging information that the NDK's toolchain compiles in, which takes it from a little over 105 MB to 14 MB, and the APK holds it compressed |
| `zipalign` | Lines the stored files up on four bytes, which has to come before the signature |
| `apksigner` | Signs the APK with Android's debug key, `~/.android/debug.keystore`, which configuring makes where it's missing. The APK then carries its signature in the v2 and v3 schemes, in a block of the archive that `unzip -l` leaves out of its list, beside the three files of the older JAR form under `META-INF`. `apksigner verify --verbose` reports it verified by the v3 scheme, and prints false for the others |

The manifest (`client/android/AndroidManifest.xml.in`) names Android's own `NativeActivity` with
`android:hasCode="false"`, since all of the app's code is in the library. It asks for the internet,
for OpenGL ES 3.0, for a screen on its side whichever way round, and for Android 10 (API 29) or
newer. The version's name is the project's, and Android's version code is
major × 1,000,000 + minor × 1,000 + patch, which makes 113000 for 0.113.0.

The manifest leaves the window's soft-input mode to `NativeActivity`, which sets
`SOFT_INPUT_ADJUST_RESIZE` on its window as it's created (`onCreate`, lines 136 to 138 of
`android/app/NativeActivity.java` in the SDK's sources for android-36.1). That call comes after
`Activity.attach` has handed the window the manifest's `android:windowSoftInputMode` (lines 9173 to
9175 of `Activity.java`), which it replaces. On the emulator, `adb shell dumpsys window windows`
shows the game's window with `sim={adjust=resize forwardNavigation}` whether the manifest carries
the attribute or leaves it out. Android leaves a window with `FLAG_FULLSCREEN` at its size when the
mode asks for a resize, as the framework's note on `SOFT_INPUT_ADJUST_RESIZE` says, which is why the
phone's keyboard comes up over the game without moving it, and with the keyboard up the window's
frame is still the whole display.

The manifest turns Android's predictive back off, with `android:enableOnBackInvokedCallback="false"`
on the application. Android 16 turns it on for an app that targets 36, and with it on, the Back key
and the swipe from the screen's edge took the player to the home screen with the game's process
still running, while the game didn't get the key. With it off, both reach the game as
`KEYCODE_BACK`, on Android 16 as on Android 13.

A swipe from the screen's edge reaches the game first as a finger landing, which Android cancels
once it takes the swipe for Back. raylib counts the cancel as the finger lifting, which would make
the swipe a tap at the edge as well, closing the bar or sending the player walking there. The
handler in front of raylib's notes the cancel, and the client's fingers forget those that are down
(`Fingers::Cancel()` in `client/touch.h`), which leaves the bar open and the player where they
stood.

The assets are the content, the fonts and the translations, at the paths the client reads them by
on a computer, with `tls/ca.crt` when the repository has one. The music and the weather's sound
effects stay out, as they do in a browser, since their licences don't let us hand them out. The
APK comes to about 6.5 MB.

The debug key suits an emulator and a phone with its developer options on. A store asks for a key
of our own that's kept out of the repository, which belongs with the release builds.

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

An app has a launching intent where a program has a command line, and what `nanommo_client` takes as
arguments the app takes as that intent's extras (`client/args.h`, `client/android/intent.h`).

| Extra | On a computer | What it sets |
|---|---|---|
| `--es host <address>` | The first argument | The login screen's Server row until a login succeeds, since another app can start the game with one, and after that the row starts with the last address a login succeeded at. Without either, it's 10.0.2.2, the emulator's name for the computer it runs on |
| `--es transport tcp` | The second argument, `tcp` | The worlds over TCP, for a network that blocks UDP |
| `--ez offline true` | `--offline` | A world of the client's own in the Meadows ([Offline](web.md#offline)) |

The client's lines go to Android's log under the tag `nanommo`, which `adb logcat -s nanommo`
follows, and raylib's go under `raylib`.

`scripts/android-smoke.sh` installs the APK, starts it offline, waits for `in the Meadows` in the
log, starts it again towards the servers, and saves a screenshot of both. It's run by hand, as CI
builds and tests the client on Linux and Windows.

## The servers

From the emulator, `localhost` is the emulator, and the computer it runs on is 10.0.2.2, which the
certificate, the world and the APK all have to agree on.

```bash
scripts/certificates.sh tls 10.0.2.2
NANOMMO_PUBLIC_HOST=10.0.2.2 docker compose up -d login server
cmake --build --preset android
adb install -r build-android/bin/nanommo.apk
adb shell am start -n com.nenuadrian.nanommo/android.app.NativeActivity
```

The servers' certificate has to name the address the client dials, which
`scripts/certificates.sh tls 10.0.2.2` adds to it, signed by the same authority. The login server
hands the client the address that a world lists as its own, which is `localhost` until
`NANOMMO_PUBLIC_HOST` says otherwise. The APK carries the authority's `ca.crt` when the repository
has one, which the client trusts ahead of a server's authority that its player trusted
([decision 14](decisions/0014-tls-with-an-authority-of-our-own.md)) through OpenSSL, which leaves
Android's trust store and its network security config out of it, while `ca.key` and the servers'
key stay in the repository's `tls` folder. The APK is packed again on each build with the
certificate as it is then. Since a copy of the repository has an authority of its own, an APK plays
on the stack it was built beside.

An APK packed without `tls/ca.crt` says so as it's built, and at its first login to a server it
shows the fingerprint of the authority the server sent, with Trust, as a downloaded client does
([decision 63](decisions/0063-a-downloaded-client-asks-for-its-server-and-trusts-a-servers-authority-once-its-player-has-compared-its-fingerprint.md)),
and keeps it in the app's own folder. The servers have to come from the same version as the APK,
since the login server lets in a client of its own major and minor version.

A phone with its developer options on takes the same APK over USB. It reaches the servers at the
computer's address on the Wi-Fi, with that address on the certificate, in `NANOMMO_PUBLIC_HOST` and
in `--es host`, as [Phones](phones.md#from-a-phone-on-the-same-wi-fi) does for a browser. So far the
app has run on the emulator, on arm64 images of Android 13 and Android 16.

## What's different on Android

| | On a computer | On Android |
|---|---|---|
| The program | An executable with `main` | `libmain.so`, which `NativeActivity` loads, with raylib's `android_main` calling our `main` |
| Arguments | The command line | The launching intent's extras |
| The log | Standard output and error | Android's log, through `client/android/log.h` |
| Drawing | OpenGL 3.3 and GLSL 3.30 | OpenGL ES 3.0 and GLSL ES 3.00 through `LoadGlsl`, as in a browser |
| The window | 1280 by 720, and resizable | The whole display in pixels, 2400 by 1080 on a Pixel 6 |
| Sizes | A point is a pixel | `PixelsPerPoint()` is the display's density over 160, which is 2.625 on a Pixel 6, and the interface, the touch controls and the distances that tell a tap from a drag scale by it |
| Files | Read from beside the program | Read from the APK's assets by the same paths, which raylib's `fopen` does for a relative path. That is why `AppFolder()` is empty there and `Readable()` asks `fopen` (`client/files.h`) |
| The settings | In the user's settings folder | `files/settings.txtpb` in the folder Android gives the app |
| Input | The keys and the mouse | Fingers, with the touch controls and a phone's layout on from the start |
| Typing | The keyboard | A bar across the top (`client/text_bar.h`) that a tap on a field opens with Android's keyboard, which `InputMethodManager` shows when asked over JNI. A handler of ours in front of raylib's turns the keys into characters with Android's `KeyCharacterMap` (`client/android/keyboard.h`) |
| Escape | The Escape key | Back, which hides the keyboard, then closes the bar, then does what Escape does |
| The safe area | The whole window | The display inside Android's insets, which are the cutout and the bars that show, read again once a second, since Android tells an app little when a phone is turned end over end (`client/android/insets.h`) |
| A texture read back | In its own format | As RGBA bytes, as in a browser (`FBO_READ_TEXTURE_AS_RGBA`) |
| The music and the weather's sound effects | In `assets`, when they're there | Left out of the APK, and the weather's sounds are made from numbers |

The servers, the protocol and the world the client runs offline are the same as on a computer.

## What it leaves for later

- The bar reads keys. Letters that a keyboard sends as text, such as ș, ț, an emoji or a swiped
  word, don't reach it yet.
- Android's gesture bar stays along the bottom edge, with the layout clear of it. Hiding it takes a
  call into the window's insets controller.
- The app has Android's default icon and a debug signature, and an APK holds one ABI. The preset's
  `arm64-v8a` is what has run, on the emulator. In a new `build-android`,
  `cmake --preset android -DANDROID_ABI=x86_64` builds and packs an APK for x86_64, which hasn't
  been run here.
- The smoke script stands in for CI here, which builds and tests the client on Linux and Windows.

## When something goes wrong

| You see | Why | Do |
|---|---|---|
| `This build runs protoc from NANOMMO_HOST_PROTOC` | `build-protoc` has no `protoc` yet | Build the `protoc` preset first |
| CMake can't find `/build/cmake/android.toolchain.cmake` | `ANDROID_NDK_HOME` isn't set | Export it, as above, then configure again |
| `The APK takes the SDK's build tools` | `ANDROID_HOME` isn't set, or the SDK lacks those build tools or that platform | Export it, or fetch them with `sdkmanager` |
| `Unrecognized option: --enable-native-access=ALL-UNNAMED` | The `java` on the `PATH` is older than 17 | Put a JDK of 17 or newer first on the `PATH`, then build again |
| `INSTALL_FAILED_UPDATE_INCOMPATIBLE` | The emulator has an APK signed with another computer's debug key | `adb uninstall com.nenuadrian.nanommo`, then install |
| `INSTALL_FAILED_NO_MATCHING_ABIS` | An x86_64 emulator, or a 32-bit phone | Use an arm64 image, which is what the app has run on. For an x86_64 emulator, `cmake --preset android -DANDROID_ABI=x86_64` in a new `build-android` builds an APK, which hasn't been run here |
| The app closes as it opens | The log says why | `adb logcat -s nanommo`, and `adb logcat -b crash` for a crash |
| `nanommo_apk: no tls/ca.crt, so this APK learns the authority of a server its player trusts` | The repository has no certificates yet | Compare the fingerprint at the first login with the one `scripts/certificates.sh tls 10.0.2.2` prints, or make the certificates first, then build and install again |
| Logging in fails over the servers' certificate | The APK has another authority's `ca.crt`, or the certificate doesn't name the address | Run `scripts/certificates.sh tls <address>`, build, install, and restart the servers |
| A world says it's at `localhost` | Its server started without `NANOMMO_PUBLIC_HOST` | Start it with `NANOMMO_PUBLIC_HOST=10.0.2.2` |
| The login server turns the client away for its version | The servers were built from another version | Build the servers from this one |
| `adb shell input tap` is sometimes missed | That tap lands and lifts inside one frame, and raylib reads the screen once a frame. A finger stays down for longer | `adb shell input swipe X Y X Y 100`, which holds for 100 ms |
| `couldn't load music/background.mp3` in the log | The music isn't in the APK | The game plays without it |
