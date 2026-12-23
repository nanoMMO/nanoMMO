#ifndef NANOMMO_CLIENT_UI_LAYOUT_H_
#define NANOMMO_CLIENT_UI_LAYOUT_H_

#include <raylib.h>

#include "client/platform/touch.h"
#include "client/ui/safe_area.h"

namespace nanommo {

/// Positions of the HUD elements in screen coordinates, scaled by the interface
/// scale. In a wide window on a computer, where mapped lands have the minimap
/// instead of the compass, they are as follows.
///
/// ```
///  +----------------------------------------------------------------+
///  | announcements        [ compass      ]               (         )|
///  |                      [ target_frame ]               ( minimap )|
///  |                      [ board        ]               (         )|
///  | party                [ boss_bar     ]                          |
///  |                                                                |
///  | [ chat        ]                                     [ events  ]|
///  | [ chat_button ]      [    hotbar    ]               [         ]|
///  +----------------------------------------------------------------+
/// ```
///
/// The chat and the events move above the hotbar in a narrow window. A touch
/// screen has this layout inside the safe area.
///
/// ```
///  +----------------------------------------------------------------+
///  | announcements [ compass, board ] [chat_button][buttons]( mini-)|
///  |               [ target_frame   ]                       (  map )|
///  | party, chat   [ boss_bar       ]                               |
///  | quests                                                         |
///  |. . . . . . . .                                     o   o       |
///  |  stick       .                                   o   o         |
///  |     (  )     .     [ player_frame ]             o  o  (attack) |
///  +----------------------------------------------------------------+
/// ```
struct Layout {
  bool touch = false;
  /// Touch screen in portrait orientation. DrawSideways() asks to rotate it.
  bool portrait = false;
  /// Empty on a computer, where it marks the position of party.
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
  /// minimap_radius is in points at scale 1.
  Box minimap;
  float minimap_radius = 0.0f;
  Vector2 quests{};
  /// Top left corner of the banners.
  Vector2 announcements{};
  Vector2 hotbar{};
  TouchControls controls;
};

/// mapped is false in a land without a minimap.
Layout LayOut(Vector2 display, SafeArea safe, bool touch, float scale,
              bool battle, bool mapped = true);

/// Full-screen prompt to rotate the phone. time in seconds.
void DrawSideways(float time);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LAYOUT_H_
