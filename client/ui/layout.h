#ifndef NANOMMO_CLIENT_UI_LAYOUT_H_
#define NANOMMO_CLIENT_UI_LAYOUT_H_

#include <raylib.h>

#include "client/platform/touch.h"
#include "client/ui/safe_area.h"

namespace nanommo {

/// Where each piece of the HUD goes, in points, for a screen. Each piece is
/// drawn inside its box, which is as big as it is at the interface's scale.
struct Layout {
  bool touch = false;
  /// A touch screen held upright, which the game asks to be turned.
  bool portrait = false;
  /// You, in the top left on a touch screen. A computer has you beside the
  /// hotbar, and the box no higher than its top, where the party goes.
  Box player_frame;
  /// The chat's button, while it's closed, and the chat, while it's
  /// open.
  Box chat_button;
  Box chat;
  /// The buttons that open the windows, in the bottom right on a
  /// computer, and on a touch screen, the bag's and the menu's, beside the
  /// chat's.
  Box buttons;
  /// The game's events, over the buttons on a computer. A touch screen keeps
  /// them in the chat.
  Box events;
  /// The compass, at the top in the middle, when there's room for it, and the
  /// target's frame under it.
  bool compass_shown = true;
  Box compass;
  Box target_frame;
  /// Campus Martius's board, and a boss's bar, each as wide as it can be.
  Box board;
  Box boss_bar;
  /// The minimap's window, and its disc's radius at a scale of one.
  Box minimap;
  float minimap_radius = 0.0f;
  /// Where the quests go on a touch screen, under the buttons, from the left.
  /// On a computer they're under the minimap.
  Vector2 quests{};
  /// The hotbar's bottom middle, on a computer.
  Vector2 hotbar{};
  /// The stick and the buttons a thumb fights with, on a touch screen.
  TouchControls controls;
};

/// Each piece's place on a screen of the size, in its safe area at the
/// interface scale. On touch the window buttons sit beside the chat's, the
/// minimap shrinks and in Campus Martius the board takes the compass's place,
/// with the minimap's room as well in a land that hides it.
Layout LayOut(Vector2 display, SafeArea safe, bool touch, float scale,
              bool battle, bool mapped = true);

/// A card over the whole screen, in the game's look, which asks for the phone
/// on its side. Its backdrop covers the world, which goes on under it. Time is
/// in seconds, which its embers rise by.
void DrawSideways(float time);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LAYOUT_H_
