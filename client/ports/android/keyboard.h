#ifndef NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_
#define NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_

#include <cstdint>
#include <string>
#include <utility>

struct AInputEvent;
struct android_app;

namespace nanommo::android {

void ShowKeyboard();
void HideKeyboard();

/// Takes the input events before raylib, for what raylib leaves out, which is
/// text, Back and cancelled gestures.
///
/// ```
///  Android --> OnInput() --+-- while typing ---> typed_
///                          +-- Back, cancel ---> back_, cancelled_
///                          +-- the rest -------> raylib's handler
/// ```
class Keyboard {
 public:
  /// With the window open, since raylib installs its handler with it.
  Keyboard();
  ~Keyboard();

  Keyboard(const Keyboard&) = delete;
  Keyboard& operator=(const Keyboard&) = delete;

  /// While true, key events go to TakeTyped() instead of raylib.
  void TypeWithKeys(bool typing) { typing_ = typing; }

  /// Code points typed since the last call, with backspace, Enter and Escape
  /// (Back) as ASCII control characters.
  std::u32string TakeTyped() { return std::exchange(typed_, {}); }

  bool TakeCancelled() { return std::exchange(cancelled_, false); }

  /// True if Back was pressed since the last call, outside a text field.
  bool TakeBack() { return std::exchange(back_, false); }

 private:
  static int32_t OnInput(android_app* app, AInputEvent* event);
  int32_t Take(android_app* app, AInputEvent* event);

  int32_t (*raylibs_)(android_app*, AInputEvent*);
  bool typing_ = false;
  std::u32string typed_;
  bool cancelled_ = false;
  bool back_ = false;
};

}  // namespace nanommo::android

#endif  // NANOMMO_CLIENT_PORTS_ANDROID_KEYBOARD_H_
