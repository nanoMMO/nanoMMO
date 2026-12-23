#ifndef NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_

#include <string>

namespace nanommo::android {

void ShowKeyboard();
void HideKeyboard();

/// While true, key events go to TakeTyped() instead of raylib.
void TypeWithKeys(bool typing);

/// Code points typed since the last call, with backspace, Enter and Escape
/// (Back) as ASCII control characters.
std::u32string TakeTyped();

/// True if a touch was cancelled since the last call, as for the Back swipe.
bool TakeCancelled();

/// True if Back was pressed since the last call, outside a text field.
bool TakeBack();

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_
