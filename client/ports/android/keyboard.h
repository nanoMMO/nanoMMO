#ifndef NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_

#include <string>

namespace nanommo::android {

void ShowKeyboard();
void HideKeyboard();

/// While a text field has the keys, they go to TakeTyped and not to raylib.
void TypeWithKeys(bool typing);

/// In Unicode, with backspace, Enter and Escape (Android's Back) as ASCII.
std::u32string TakeTyped();

/// Since this was last asked, as Android does for a swipe for Back.
bool TakeCancelled();

/// Since this was last asked, outside a text field.
bool TakeBack();

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_
