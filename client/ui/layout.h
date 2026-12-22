#ifndef NANOMMO_CLIENT_UI_LAYOUT_H_
#define NANOMMO_CLIENT_UI_LAYOUT_H_

#include <raylib.h>

#include "client/platform/touch.h"
#include "client/ui/looks/look.h"
#include "client/ui/safe_area.h"

namespace nanommo {

/// Where each piece of the HUD goes, in points, at the interface's scale.
struct Layout {
  bool touch = false;
  /// A touch screen held upright, which the game asks to be turned.
  bool portrait = false;
  /// Empty on a computer, where it says where the party goes.
  Box player_frame;
  Vector2 party{};
  Box chat_button;
  Box chat;
  Box buttons;
  Box events;
  bool compass_shown = true;
  Box compass;
  Box target_frame;
  Box board;
  Box boss_bar;
  /// The radius at a scale of one.
  Box minimap;
  float minimap_radius = 0.0f;
  Vector2 quests{};
  /// The corner that announcements come from.
  Vector2 announcements{};
  Vector2 hotbar{};
  TouchControls controls;
};

/// mapped is false in a land that hides the minimap.
Layout LayOut(Vector2 display, SafeArea safe, bool touch, float scale,
              bool battle, bool mapped = true,
              UiLook look = UiLook::kWineAndGold);

/// A card that asks for the phone on its side. Time is in seconds.
void DrawSideways(float time);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LAYOUT_H_
