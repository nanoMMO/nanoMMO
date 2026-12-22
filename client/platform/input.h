#ifndef NANOMMO_CLIENT_PLATFORM_INPUT_H_
#define NANOMMO_CLIENT_PLATFORM_INPUT_H_

#include <optional>

#include <raylib.h>

#include "client/platform/touch.h"

namespace nanommo {

/// Call it once a frame, before the rest of the input is read.
void ReadTouch(const TouchControls& controls);

const Fingers& TouchFingers();

/// Call it once a frame, before the rest of the input is read.
void ReadWheel();

/// In notches, or parts of one from a trackpad, with up and away positive.
float WheelMove();

/// While a text field takes the keys from the game.
bool Writing();

/// While they go to a text field, or to a menu over the whole screen.
bool Typing();
void GiveKeysToMenu(bool given);

/// Since this was last asked. On Android, Back is its Escape.
bool EscapePressed();

/// x is to the right and z toward the camera, each from -1 to 1.
Vector3 Movement();

bool Running();

bool Attacking();

/// From zero, or from nine with Shift held.
std::optional<int> HotbarKey();

bool ClickedWorld();

/// While the pointer's off the GUI's windows.
std::optional<Vector2> PointerPosition();

/// A double click, or a tap on a touch screen.
bool WalkHere();

/// In radians.
float CameraTurn(float seconds);

/// In radians, up over the player when positive.
float CameraTilt();

/// As a share of its distance.
float CameraZoom();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_INPUT_H_
