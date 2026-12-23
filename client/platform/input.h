#ifndef NANOMMO_CLIENT_PLATFORM_INPUT_H_
#define NANOMMO_CLIENT_PLATFORM_INPUT_H_

#include <optional>

#include <raylib.h>

#include "client/platform/touch.h"

namespace nanommo {

/// Once per frame, before other input is read.
void ReadTouch(const TouchControls& controls);

const Fingers& TouchFingers();

void ReadWheel();

/// Notches, fractional on a trackpad. Positive is away from the user.
float WheelMove();

bool Writing();

/// True while a text field or the full-screen menu takes the keys.
bool Typing();
void GiveKeysToMenu(bool given);

/// True once per press. Includes Back on Android.
bool EscapePressed();

/// Camera-relative, x to the right, z toward the camera. Components in [-1, 1].
Vector3 Movement();

bool Running();

/// The attack disc of a touch screen. The key is the hotbar's.
bool AttackDiscHeld();

/// Space, or the disc of a touch screen.
bool Jumping();

/// A swimmer's vertical input. 1 rises, -1 dives.
///
/// ```
///   up    Space  R   jump disc
///   down         F   attack disc
/// ```
float Rising();

/// Keys in a row of the hotbar, 1 to 9 and 0.
inline constexpr int kHotbarKeys = 10;

/// Slot index of a key pressed in this frame, plus kHotbarKeys with Shift.
std::optional<int> HotbarKey();
/// Also while a window has the keys.
std::optional<int> PressedHotbarKey();

/// Whether the key of a slot is down, with Shift or without.
bool HotbarKeyHeld(int slot);

bool ClickedWorld();

/// The mouse button of the last ClickedWorld() is still down.
bool ClickHeld();

/// nullopt over an ImGui window.
std::optional<Vector2> PointerPosition();

/// A double click, or a tap on a touch screen.
bool WalkHere();

float CameraTurn(float seconds);

/// Radians. Positive raises the camera.
float CameraTilt();

/// Fraction of the camera distance. Positive zooms in.
float CameraZoom();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_INPUT_H_
