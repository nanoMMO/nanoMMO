#ifndef NANOMMO_CLIENT_LAYOUT_H_
#define NANOMMO_CLIENT_LAYOUT_H_

#include <raylib.h>

#include "client/safe_area.h"
#include "client/touch.h"

namespace nanommo {

/// Where each piece of the HUD goes, in points, for a screen. Each piece is
/// drawn inside its box, which is as big as it is at the interface's scale.
struct Layout {
  bool touch = false;
  /// A touch screen held upright, which the game asks to be turned.
  bool portrait = false;
  /// You, in the top left.
  Box player_frame;
  /// The chat's round button, while it's closed, and the chat, while it's
  /// open.
  Box chat_button;
  Box chat;
  /// The round buttons that open the windows, in the bottom right on a
  /// computer, and on a touch screen, the bag's and the menu's, beside the
  /// chat's.
  Box buttons;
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

/// Each piece's place on a screen of the size, inside its safe area, at the
/// interface's scale. On a computer they're where they've always been, along
/// the edges. On a touch screen, which is a phone on its side, the edges are
/// shorter, so the windows' buttons go beside the chat's, under you, the
/// minimap is smaller, and in Campus Martius the board takes the compass's
/// place. The touch controls keep the bottom corners.
Layout LayOut(Vector2 display, SafeArea safe, bool touch, float scale,
              bool battle);

/// A card over the whole screen, in the game's look, which asks for the phone
/// on its side. Its backdrop covers the world, which goes on under it. Time is
/// in seconds, which its embers rise by.
void DrawSideways(float time);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_LAYOUT_H_
