#ifndef NANOMMO_CLIENT_PLATFORM_INPUT_H_
#define NANOMMO_CLIENT_PLATFORM_INPUT_H_

#include <optional>

#include <raylib.h>

#include "client/platform/touch.h"

namespace nanommo {

/// Once per frame, before other input is read.
void ReadTouch(const TouchControls& controls);

const Fingers& TouchFingers();

/// Once per frame, before other input is read.
void ReadWheel();

/// Notches, fractional on a trackpad. Positive is away from the user.
float WheelMove();

/// True while a text field has the keyboard focus.
bool Writing();

/// True while a text field or the full-screen menu takes the keys.
bool Typing();
void GiveKeysToMenu(bool given);

/// True once per press. Includes Back on Android.
bool EscapePressed();

/// Camera-relative, x to the right, z toward the camera. Components in [-1, 1].
Vector3 Movement();

bool Running();

bool Attacking();

/// Slot index, 0 to 8, or 9 to 17 with Shift.
std::optional<int> HotbarKey();

bool ClickedWorld();

/// nullopt over an ImGui window.
std::optional<Vector2> PointerPosition();

/// A double click, or a tap on a touch screen.
bool WalkHere();

/// Radians.
float CameraTurn(float seconds);

/// Radians. Positive raises the camera.
float CameraTilt();

/// Fraction of the camera distance. Positive zooms in.
float CameraZoom();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_INPUT_H_
