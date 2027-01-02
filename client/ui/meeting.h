#ifndef NANOMMO_CLIENT_UI_MEETING_H_
#define NANOMMO_CLIENT_UI_MEETING_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"

namespace nanommo {

/// Who is around the player, and the camera that shows them.
struct Company {
  const std::vector<Figure>& figures;
  Camera3D camera{};
  /// Action::kUse went down in this frame, and is for the one who talks.
  bool answers = false;
  bool touch = false;
  /// Where the minimap and the quests under it begin, in pixels from the left.
  std::optional<float> tracker;
};

/// Level of the player, 1 before they're in the world.
int YourLevel(const Company& company);

/// Whether the player went too far from the NPC to go on talking.
bool WalkedAway(const Company& company, uint32_t npc);

/// Left edge of a window `width` wide that covers neither of two people, whose
/// places across the screen are `you` and `them`. To the right of both if
/// there's room up to `free`, else to their left, else where it covers the
/// least. All in pixels.
float BesideBoth(float screen, float free, float you, float them, float width);

/// BeginPanel() for the window of an NPC. It opens beside the player and the
/// NPC, or under them on a screen that is taller than wide.
void BeginMeeting(const Company& company, uint32_t npc, const std::string& name,
                  float width, bool* open);

/// KeyedButton() for a talk. True when it was clicked or the key went down.
bool AnswerButton(const Company& company, const char* label);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_MEETING_H_
