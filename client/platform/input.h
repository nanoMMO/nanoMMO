#ifndef NANOMMO_CLIENT_PLATFORM_INPUT_H_
#define NANOMMO_CLIENT_PLATFORM_INPUT_H_

#include <array>
#include <optional>

#include <raylib.h>

#include "client/platform/controls.h"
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

/// Tab has put the focus on a control of a window, see ui/control.h.
bool Navigating();
/// One of the keys that the window takes meanwhile.
bool ForWindow(int key);
/// A window that isn't part of the HUD is open, such as the bag or a question.
bool WindowInFront();

/// Keys in a row of the hotbar.
inline constexpr int kHotbarKeys = 10;

/// Slot index of a key pressed in this frame, plus kHotbarKeys with Shift. Also
/// while a window has the keys. nullopt while CommandHeld().
std::optional<int> PressedHotbarKey();

/// Cmd or Ctrl, on all systems.
bool CommandHeld();

/// 1 to 9 pressed in this frame while CommandHeld().
std::optional<int> PressedCommandNumber();

/// A press of the mouse that turns out as a click or as a drag.
class Press {
 public:
  void Start(Vector2 at);

  /// Once per frame. True at the release of a press that stayed within
  /// 5 points.
  bool Update(Vector2 at, bool down);

  bool dragging() const { return at_ && dragged_; }

 private:
  std::optional<Vector2> at_;
  bool dragged_ = false;
};

/// Camera-relative, x to the right, z toward the camera, of a movement key by
/// index.
Vector3 MovementOf(int key);

/// Whether a movement, camera-relative as Input::Movement(), walks backwards.
/// Without a run, and toward the camera or up to 45 degrees off, which S with A
/// or D is. `was` widens that to 55 degrees, or a thumb on the line would turn
/// the player round and back.
///
/// ```
///            -z  ahead
///             |
///    walks    |    walks
///   ----------+----------
///       \    |z    /
///        \ backs  /     toward the camera
/// ```
bool WalksBack(Vector3 movement, bool run, bool was);

/// The way of the camera as the player wants it, from the usual one in radians.
float Turned(float turn, const ControlSettings& settings);
float Tilted(float tilt, const ControlSettings& settings);

/// The left button is down on the world.
bool ClickHeld();

/// The keys, the mouse and the fingers, as the actions of the game. App reads
/// it once per frame and passes it on.
///
/// ```
///  raylib keys, mouse ----------------------------+
///  raylib touch points --> Fingers ---------------+--> Input --> App
///  raylib gamepads --> ReadPads() --> PlayersPad() +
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

  /// Once per frame, before the rest is used. settings are the player's.
  void Read(const TouchControls& controls, const ControlSettings& settings);

  const Fingers& fingers() const { return fingers_; }

  /// Notches, fractional on a trackpad. Positive is away from the user.
  float wheel() const { return wheel_; }

  /// True while a text field or the full-screen menu takes the keys.
  bool Typing() const { return menu_has_keys_ || Writing(); }
  void GiveKeysToMenu(bool given);

  /// Ends a walk that StayingKeys keeps going.
  void Halt() { staying_.Halt(); }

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

  /// The key, or the disc of a touch screen.
  bool Jumping() const;

  /// The key, or the disc of a touch screen.
  bool Dashing() const;

  /// The key was pressed in this frame.
  bool PickedNext() const;

  /// A swimmer's vertical input. 1 rises, -1 dives.
  ///
  /// ```
  ///   up    Action::kJump   jump disc
  ///   down  Action::kDash   dash disc
  /// ```
  float Rising() const;

  /// The right button went up on the world without having turned the camera.
  bool ClickedMenu() const { return menu_clicked_; }

  /// A press of the left button on open ground, or a tap there. The button
  /// turns the camera while it is dragged from there, as the right one does. A
  /// trackpad's drag with three fingers is a drag of the left button.
  void PressGround();

  /// True once after PressGround(), at the release of the button unless it was
  /// dragged.
  bool ClickedGround() const { return ground_clicked_; }

  /// PressedHotbarKey(), unless Typing().
  std::optional<int> HotbarKey() const;

  /// Whether the key of a slot is down, with Shift or without.
  bool HotbarKeyHeld(int slot) const;

  bool ClickedWorld() const;

  /// nullopt over an ImGui window.
  std::optional<Vector2> PointerPosition() const;

  /// A double click, or a tap on a touch screen.
  bool WalkHere() const;

  /// Radians, times ControlSettings::camera_speed.
  float CameraTurn(float seconds) const;

  /// Radians. Positive raises the camera, unless the player turned it around.
  float CameraTilt(float seconds) const;

  /// Fraction of the camera distance. Positive zooms in.
  float CameraZoom() const;

#ifdef __ANDROID__
  android::Keyboard& keyboard() { return keyboard_; }
#endif

 private:
  /// How far the mouse has dragged the camera in this frame, in points.
  Vector2 Dragged() const;

#ifdef __EMSCRIPTEN__
  static bool OnWheel(int type, const EmscriptenWheelEvent* event, void* input);
#endif

  ControlSettings settings_;
  StayingKeys staying_;
  Fingers fingers_;
  float wheel_ = 0.0f;
  /// Notches of a gamepad's stick.
  float pad_zoom_ = 0.0f;
  bool menu_has_keys_ = false;
  /// Of PressGround().
  Press ground_;
  bool ground_clicked_ = false;
  Press right_;
  bool menu_clicked_ = false;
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
