# 60. On Android, text fields type through a bar the client draws, with the keyboard asked for over JNI

## Status

Accepted

## Context

Episode 112 built the client as an Android app
([0059](0059-the-android-client-is-the-desktop-client-built-with-the-ndk-in-an-apk-made-without-gradle.md)),
which played offline with a computer's layout. Logging in takes a name and a password, and a
`NativeActivity` has a window to draw in and a queue of input events, while the keyboard, the
launching intent and the window's insets belong to Android's Java. None of the Java in the APK is
ours.

Episode 111 had already met a phone's keyboard in a page
([0058](0058-phones-lay-the-hud-out-in-landscape-and-type-through-the-pages-own-text-field.md)),
where the text fields tell the page their places and a bar across the top takes the typing.

## Decision

- **JNI where the NDK has no call.** `client/ports/android/` calls Java from the game's thread, with the
  thread joined to Java's for the length of a call, since raylib joins and leaves around its own
  calls. The launching intent's extras, the keyboard, a key's character and the insets come this
  way, which keeps our own Java out of the APK.
- **Episode 111's text fields, with a bar the client draws.** A tap on a field opens a bar across
  the top (`client/platform/text_bar.h`), above Android's keyboard, with the field's text, its hint and
  stars for a password. The fields are told what's typed as they are in a page.
- **`InputMethodManager` shows the keyboard.** The NDK's own `ANativeActivity_showSoftInput` asks
  on the activity's content view, which Android turns down, since the view with the window's focus
  is the window's top one. The client asks `InputMethodManager` with that view.
- **Keys become characters in a handler of ours.** It stands in front of raylib's, which turns
  keys into the game's own and keeps no characters, and it asks Android's `KeyCharacterMap` for
  each key's character. Back hides the keyboard, then closes the bar, and outside a field does what
  Escape does.
- **Sizes in points, inside Android's insets.** raylib measures an Android screen in pixels, and
  `PixelsPerPoint()` carries the display's density to the interface, the touch controls and the
  distances that tell a tap from a drag. The safe area is the display inside the cutout and the
  bars that show.

## Alternatives considered

- ImGui's own text fields fed with the keyboard's characters. On a phone on its side the keyboard
  covers most of the fields, which the bar across the top had already settled for a page.
- An activity in Java with an `EditText` over the game, or `GameActivity` with its `GameTextInput`.
  Both read all that a keyboard sends, and both bring Java and Gradle into an APK that decision 59
  kept free of them.
- raylib's own keys for Back and for typing. raylib reads the keys once a frame and keeps no
  characters, and a swipe from the screen's edge presses and lets go of Back inside one frame.

## Consequences

- On the emulator the app logs in to the stack at 10.0.2.2 and plays over UDP, with the touch
  controls and a phone's layout clear of the cutout.
- A call into Android's Java is written by hand over JNI in `client/ports/android/`.
- The bar reads keys, which leaves letters that a keyboard sends as text, such as ș, ț or a swiped
  word, for a later episode, with a hidden gesture bar.
- `scripts/android-smoke.sh` checks the APK by hand on an emulator, since CI builds the client for
  computers and for a browser.
- An iPhone build takes the same seams, which are `Args`, `AppFolder()`, `PixelsPerPoint()`, the
  safe area and the text bar.
