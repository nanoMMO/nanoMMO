#ifndef NANOMMO_CLIENT_UI_LOOKS_PLATES_H_
#define NANOMMO_CLIENT_UI_LOOKS_PLATES_H_

#include <cstdint>
#include <map>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/nameplates.h"
#include "client/figures/telegraphs.h"
#include "client/ui/layout.h"

namespace nanommo::looks {

/// What's over a head, by who it is.
struct Plate {
  enum class Kind { kYou, kAlly, kPlayer, kNpc, kFoe };
  Kind kind = Kind::kPlayer;
  const Figure* figure = nullptr;
  /// On the screen, and how far from you in meters.
  ImVec2 at;
  float away = 0.0f;
  /// Pointed at, or of a kind the settings always name.
  bool asked = false;
  bool target = false;
  /// Of its name, once it's known to have room.
  ImVec2 extent;
  bool named = false;
  float shown = 1.0f;
};

/// Names those asked for, your party, then the few nearest, where they have
/// room between the taken boxes. The rest get a mark. The far come first.
void Settle(std::vector<Plate>& plates, const std::vector<ImVec4>& taken);

/// Where the HUD is, for a name not to be under it.
std::vector<ImVec4> TakenBy(const Layout& layout, bool party);

/// enemy is the guild at war with ours, and rival_of our own faction.
void DrawPlates(const std::vector<Figure>& figures, const Camera3D& camera,
                const std::map<uint32_t, Telegraph>& telegraphs,
                std::string_view enemy, uint32_t rival_of,
                const Noticed& noticed);

/// What someone says, printed on a slip of paper.
void DrawBubble(ImDrawList* draw, ImVec2 min, ImVec2 max, ImVec2 tip,
                bool pointed, ImFont* font, float size,
                const std::vector<std::string>& rows, float alpha);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_PLATES_H_
