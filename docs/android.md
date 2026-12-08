# The client on Android

The client builds for Android with the NDK, as a native library in an APK that the SDK's
command-line tools pack and sign, without Gradle. It's the C++ that runs on a computer and in a
browser. In this version the app plays offline, laid out as on a computer in the display's pixels,
which makes its windows small on a phone, while the servers, the touch controls and typing come
with the next version.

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
| `aapt2 compile` | Compiles the one resource, a theme that lets the game draw under a phone's cutout. On the Android 13 that the emulator runs, a window on its side keeps clear of the cutout by default, with a black band where the world would be |
| `aapt2 link` | Packs the manifest, the theme and the assets against the platform's `android.jar` |
| `zip` | Adds `lib/arm64-v8a/libmain.so`, stripped of the debugging information that the NDK's toolchain compiles in, which takes it from a little over 105 MB to 14 MB, and the APK holds it compressed |
| `zipalign` | Lines the stored files up on four bytes, which has to come before the signature |
| `apksigner` | Signs the APK with Android's debug key, `~/.android/debug.keystore`, which configuring makes where it's missing. The APK then carries its signature in the v2 and v3 schemes, in a block of the archive that `unzip -l` leaves out of its list, beside the three files of the older JAR form under `META-INF`. `apksigner verify --verbose` reports it verified by the v3 scheme, and prints false for the others |

The manifest (`client/android/AndroidManifest.xml.in`) names Android's own `NativeActivity` with
`android:hasCode="false"`, since all of the app's code is in the library. It asks for the internet,
for OpenGL ES 3.0, for a screen on its side whichever way round, and for Android 10 (API 29) or
newer. The version's name is the project's, and Android's version code is
major × 1,000,000 + minor × 1,000 + patch, which makes 112000 for 0.112.0.

The assets are the content, the fonts, the translations and the models, at the paths the client
reads them by on a computer, with `tls/ca.crt` when the repository has one. The music and the
recordings stay out, as they do in a browser, since their licences don't let us hand them out. The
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
adb shell am start -n com.nenuadrian.nanommo/android.app.NativeActivity
adb logcat -s nanommo
```

A clone that has no certificates yet builds an APK without `tls/ca.crt`, which plays offline in the
Meadows ([Offline](web.md#offline)) and says so in the log. With the certificate in it the app
opens at the login screen towards `localhost`, which on a phone is the phone, and it has no keyboard
to type with yet.

The client's lines go to Android's log under the tag `nanommo`, which `adb logcat -s nanommo`
follows, and raylib's go under `raylib`.

## What's different on Android

| | On a computer | On Android |
|---|---|---|
| The program | An executable with `main` | `libmain.so`, which `NativeActivity` loads, with raylib's `android_main` calling our `main` |
| The log | Standard output and error | Android's log, through `client/android/log.h` |
| Drawing | OpenGL 3.3 and GLSL 3.30 | OpenGL ES 3.0 and GLSL ES 3.00 through `LoadGlsl`, as in a browser |
| The window | 1280 by 720, and resizable | The whole display in pixels, 2400 by 1080 on a Pixel 6 |
| Files | Read from beside the program | Read from the APK's assets by the same paths, which raylib's `fopen` does for a relative path. That is why `AppFolder()` is empty there and `Readable()` asks `fopen` (`client/files.h`) |
| The settings | In the user's settings folder | `files/settings.txtpb` in the folder Android gives the app |
| A texture read back | In its own format | As RGBA bytes, as in a browser (`FBO_READ_TEXTURE_AS_RGBA`) |
| The music and the weather's recordings | In `assets`, when they're there | Left out of the APK, and the weather's sounds are made from numbers |

The world the client runs offline is the same as on a computer.

## What it leaves for later

- The servers, the touch controls, a phone's layout and typing, which the next version brings.
- The app has Android's default icon and a debug signature, and an APK holds one ABI. The preset's
  `arm64-v8a` is what has run, on the emulator. In a new `build-android`,
  `cmake --preset android -DANDROID_ABI=x86_64` builds and packs an APK for x86_64, which hasn't
  been run here.
- CI builds the client for computers and for a browser, and this build is run by hand.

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
| `couldn't load music/background.mp3` in the log | The music isn't in the APK | The game plays without it |
