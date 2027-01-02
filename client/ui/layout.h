#ifndef NANOMMO_CLIENT_UI_LAYOUT_H_
#define NANOMMO_CLIENT_UI_LAYOUT_H_

#include <raylib.h>

#include "client/platform/touch.h"
#include "client/ui/safe_area.h"

namespace nanommo {

/// What the board at the top left counts, see battle_board.h.
enum class Board { kNone, kBattle, kGuildWar, kDungeon };

/// What the HUD has to find room for.
struct HudParts {
  Board board = Board::kNone;
  /// Of the land. The room for it stays free when the player turns it off.
  bool minimap = true;
  bool compass = true;
  /// Whether there are others to list.
  bool party = false;
};

/// Positions of the HUD elements in screen coordinates, scaled by the interface
/// scale. In a wide window on a computer they are as follows.
///
/// ```
///  +----------------------------------------------------------------+
///  | [ board ]            [ compass      ]               (         )|
///  | announcements        [ target_frame ]               ( minimap )|
///  |                      [ boss_bar     ]               (         )|
///  | party                                                          |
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
  bool portrait = false;
  /// Empty on a computer, where it marks the position of party.
  Box player_frame;
  Vector2 party{};
  /// The lower end of the party list on a computer.
  float party_foot = 0.0f;
  Box chat_button;
  Box chat;
  Box buttons;
  Box events;
  bool compass_shown = true;
  Box compass;
  Box target_frame;
  /// With room for the tallest board of that kind.
  Box board;
  Box boss_bar;
  /// minimap_radius is in points at scale 1.
  Box minimap;
  float minimap_radius = 0.0f;
  Vector2 quests{};
  /// With room for the first quest alone.
  bool one_quest = false;
  /// Ends beside the target, above the party and the chat.
  Box announcements;
  Vector2 hotbar{};
  TouchControls controls;
};

Layout LayOut(Vector2 display, SafeArea safe, bool touch, float scale,
              const HudParts& parts = {}, float pixels_per_point = 1.0f);

/// Full-screen prompt to rotate the phone. time in seconds.
void DrawSideways(float time);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_LAYOUT_H_
