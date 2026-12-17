#ifndef NANOMMO_CLIENT_PLATFORM_INPUT_H_
#define NANOMMO_CLIENT_PLATFORM_INPUT_H_

#include <raylib.h>

#include <optional>

#include "client/platform/touch.h"

namespace nanommo {

/// Reads the fingers on a touch screen for this frame, with what's under each
/// as it lands, of the GUI's windows and the touch controls. Once a frame,
/// before the rest of the input is read.
void ReadTouch(const TouchControls& controls);

/// The fingers, as this frame's ReadTouch found them.
const Fingers& TouchFingers();

/// Reads how far the mouse wheel, or two fingers on a trackpad, turned since
/// the last frame. Once a frame, before the rest of the input is read.
void ReadWheel();

/// How far the wheel turned this frame, as ReadWheel found it, in notches,
/// with a turn up and away from the player positive. A trackpad gives parts
/// of a notch.
float WheelMove();

/// Whether the player is typing into a text field, such as the chat's, or the
/// page's bar on a touch screen, which takes the keys from the game.
bool Typing();

/// Whether Escape went down since this was last asked, which is once a frame.
/// On Android, Back is its Escape.
bool EscapePressed();

/// x is to the right and z is towards the camera, each -1, 0 or 1, from the
/// keys, and on a touch screen, the stick's way at full length.
Vector3 Movement();

/// With Shift, or the stick pushed far.
bool Running();

/// With Space, or the attack button held.
bool Attacking();

/// Which of the number keys, from 1 to 9, went down this frame, as a slot
/// from zero, or, with Shift held, from nine, for the row above.
std::optional<int> HotbarKey();

/// Whether the left button went down this frame on the world, and not on one
/// of the GUI's windows, or on a touch screen, whether the world was tapped.
bool ClickedWorld();

/// Where the player points at the world, which is the mouse while it's off the
/// GUI's windows, and on a touch screen, a finger the world owns, or where it
/// was tapped.
std::optional<Vector2> PointerPosition();

/// Whether the player asked to walk to where they point, with a double click,
/// or a tap on a touch screen.
bool WalkHere();

/// How far to turn the camera this frame, in radians, with Q and E, or the
/// mouse, dragged with the right button down, or a finger dragged across the
/// world.
float CameraTurn(float seconds);

/// How far to tilt the camera this frame, in radians, up over the player or
/// down towards the ground, with the mouse, dragged with the right button
/// down, or a finger dragged across the world.
float CameraTilt();

/// How much closer to bring the camera this frame, as a share of its
/// distance, from the mouse wheel, or two fingers pinched apart.
float CameraZoom();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_INPUT_H_
