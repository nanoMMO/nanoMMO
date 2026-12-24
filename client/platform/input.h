#ifndef NANOMMO_CLIENT_PLATFORM_INPUT_H_
#define NANOMMO_CLIENT_PLATFORM_INPUT_H_

#include <array>
#include <optional>

#include <raylib.h>

#include "client/platform/double_tap.h"
#include "client/platform/touch.h"

#ifdef __ANDROID__
#include "client/ports/android/keyboard.h"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace nanommo {

/// True while a text field takes the keys.
bool Writing();

/// Keys in a row of the hotbar, 1 to 9 and 0.
inline constexpr int kHotbarKeys = 10;

/// Slot index of a key pressed in this frame, plus kHotbarKeys with Shift. Also
/// while a window has the keys.
std::optional<int> PressedHotbarKey();

/// Camera-relative, x to the right, z toward the camera, of a movement key by
/// its index.
Vector3 MovementOf(int key);

/// The left button is down on the world.
bool ClickHeld();

/// The keys, the mouse and the fingers, as the actions of the game. App reads
/// it once per frame and passes it on.
///
/// ```
///  raylib keys, mouse ----------------------------+
///  raylib touch points --> Fingers ---------------+--> Input --> App
///  browser  OnWheel() ------> turned_ --> wheel_ -+              Hotbar
///  Android  android::Keyboard, Back, cancelled ---+              Gui
/// ```
class Input {
 public:
  /// Needs the window, whose events it reads.
  Input();
  ~Input();

  Input(const Input&) = delete;
  Input& operator=(const Input&) = delete;

  /// Once per frame, before the rest is used.
  void Read(const TouchControls& controls);

  const Fingers& fingers() const { return fingers_; }

  /// Notches, fractional on a trackpad. Positive is away from the user.
  float wheel() const { return wheel_; }

  /// True while a text field or the full-screen menu takes the keys.
  bool Typing() const { return menu_has_keys_ || Writing(); }
  void GiveKeysToMenu(bool given) { menu_has_keys_ = given; }

  /// True once per press. Includes Back on Android.
  bool EscapePressed();

  /// Camera-relative, x to the right, z toward the camera. Components in
  /// [-1, 1].
  Vector3 Movement() const;

  /// Whether each movement key is down, for DoubleTap. False while Typing().
  std::array<bool, DoubleTap::kKeys> MovementKeys() const;

  bool Running() const;

  /// The attack disc of a touch screen. The key is the hotbar's.
  bool AttackDiscHeld() const;

  /// Space, or the disc of a touch screen.
  bool Jumping() const;

  /// V, or the disc of a touch screen.
  bool Dashing() const;

  /// A swimmer's vertical input. 1 rises, -1 dives.
  ///
  /// ```
  ///   up    Space   jump disc
  ///   down  V       dash disc
  /// ```
  float Rising() const;

  /// PressedHotbarKey(), unless Typing().
  std::optional<int> HotbarKey() const;

  /// Whether the key of a slot is down, with Shift or without.
  bool HotbarKeyHeld(int slot) const;

  bool ClickedWorld() const;

  /// nullopt over an ImGui window.
  std::optional<Vector2> PointerPosition() const;

  /// A double click, or a tap on a touch screen.
  bool WalkHere() const;

  float CameraTurn(float seconds) const;

  /// Radians. Positive raises the camera.
  float CameraTilt() const;

  /// Fraction of the camera distance. Positive zooms in.
  float CameraZoom() const;

#ifdef __ANDROID__
  android::Keyboard& keyboard() { return keyboard_; }
#endif

 private:
#ifdef __EMSCRIPTEN__
  static bool OnWheel(int type, const EmscriptenWheelEvent* event, void* input);
#endif

  Fingers fingers_;
  float wheel_ = 0.0f;
  bool menu_has_keys_ = false;
#ifdef __EMSCRIPTEN__
  // Emscripten's GLFW rounds each wheel event up to a whole notch.
  bool listening_ = false;
  float turned_ = 0.0f;
#endif
#ifdef __ANDROID__
  android::Keyboard keyboard_;
#endif
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_INPUT_H_
