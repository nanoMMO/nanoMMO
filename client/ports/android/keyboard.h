#ifndef NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_

#include <string>

namespace nanommo::android {

/// Brings up the phone's keyboard, and puts it away.
void ShowKeyboard();
void HideKeyboard();

/// Whether the keys are for a text field. While they are, each key pressed
/// waits for TakeTyped, and raylib, which turns keys into the game's own and
/// keeps no characters, isn't told of them.
void TypeWithKeys(bool typing);

/// What's been typed since the last call, in Unicode, with backspace, Enter and
/// Escape (Android's Back) as their ASCII characters. It keeps a key that comes
/// and goes between two frames, which raylib would miss.
std::u32string TakeTyped();

/// Whether Android has taken the fingers on the screen since it was last
/// asked, as it does with a swipe from the screen's edge for Back, once it
/// has handed the game the finger's landing.
bool TakeCancelled();

/// Whether Back was pressed since it was last asked, outside a text field. A
/// swipe from the screen's edge presses and lets go of it at once, which
/// raylib, asked once a frame whether the key is down, can miss.
bool TakeBack();

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_
