#ifndef NANOMMO_CLIENT_PLATFORM_GAMEPAD_H_
#define NANOMMO_CLIENT_PLATFORM_GAMEPAD_H_

#include <array>
#include <bitset>
#include <cstddef>
#include <optional>

#include <raylib.h>

#include "client/platform/key_table.h"

namespace nanommo {

/// By raylib's GamepadButton, which has the layout of an Xbox controller.
inline constexpr std::size_t kPadButtons = GAMEPAD_BUTTON_RIGHT_THUMB + 1;

struct PadState {
  std::bitset<kPadButtons> down;
  /// x to the right and y down, [-1, 1].
  Vector2 left{0.0f, 0.0f};
  Vector2 right{0.0f, 0.0f};
};

/// All gamepads that are connected as one, since a player may use two devices
/// at a time, or play with a helper. nullopt without one.
std::optional<PadState> ReadPads();

/// Button of an action, with the left trigger held or without.
struct PadButton {
  int button = GAMEPAD_BUTTON_UNKNOWN;
  bool left_trigger = false;
};
std::optional<PadButton> PadButtonOf(Action action);

/// ```
///   raylib --> ReadPads() --> Update()
///                               |
///         the world  -----------+-----------  a window in front
///   KeyPressed(Action)                   KeyDown(), as the keyboard's
///   KeyHeld(Action)                        d-pad   the arrows
///   Walk(), Runs()                         A       Enter
///   Look(), Zoom()                         B       Escape
///                                          LB, RB  Page up and down
/// ```
///
/// A button does the same from press to release. One that closes a
/// window doesn't jump, and a slot stays held as the trigger goes up.
class Gamepad {
 public:
  /// Where the buttons go.
  struct Place {
    /// A window waits for an answer. The first press of the d-pad or A is Tab,
    /// which goes into it.
    bool window = false;
    /// The focus is on a control of it.
    bool focus = false;
    /// The window is the menu, where LB and RB turn the page.
    bool menu = false;
  };

  /// Once per frame. Releases all of it without a state.
  void Update(const std::optional<PadState>& state, const Place& place);

  /// In this frame.
  bool Pressed(Action action) const;
  bool Held(Action action) const;

  /// Keys of the keyboard that the buttons stand for, as raylib's KeyboardKey.
  static constexpr std::array kKeys = {
      KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_ENTER, KEY_ESCAPE, KEY_TAB};
  bool KeyPressed(int key) const;
  bool KeyDown(int key) const;

  /// Unit vector of the left stick, y down, or zero near the middle.
  Vector2 Walk() const;
  /// The left stick is close to the edge.
  bool Runs() const { return runs_; }

  /// The right stick, finer near the middle.
  Vector2 Look() const;
  /// The right stick up or down with the left trigger held, 1 is closer.
  float Zoom() const;

  /// The last input came from a gamepad, and the texts name gamepad buttons.
  bool in_use() const { return in_use_; }
  /// The keyboard, the mouse or a finger was used.
  void GiveWay() { in_use_ = false; }

 private:
  /// Of a button from press to release.
  struct Role {
    std::optional<Action> action;
    int key = KEY_NULL;
    bool fresh = false;
  };

  static Role RoleOf(int button, bool left_trigger, const Place& place);

  PadState state_;
  std::array<Role, kPadButtons> roles_{};
  bool runs_ = false;
  bool in_use_ = false;
};

/// The one that KeyPressed(), KeyHeld() and KeyName() ask, which Input updates.
Gamepad& PlayersPad();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_GAMEPAD_H_
