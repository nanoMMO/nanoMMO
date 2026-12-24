#ifndef NANOMMO_CLIENT_UI_LOOKS_PLATES_H_
#define NANOMMO_CLIENT_UI_LOOKS_PLATES_H_

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/emblems.h"
#include "client/figures/nameplates.h"
#include "client/figures/telegraphs.h"
#include "client/ui/layout.h"

namespace nanommo::looks {

struct Plate {
  enum class Kind { kYou, kAlly, kPlayer, kNpc, kFoe };
  Kind kind = Kind::kPlayer;
  const Figure* figure = nullptr;
  /// Screen position, and meters from the player.
  ImVec2 at;
  float away = 0.0f;
  /// Under the mouse pointer, or of a kind that always shows its name.
  bool asked = false;
  bool target = false;
  /// Size of the name in pixels. named is set if it fits.
  ImVec2 extent;
  bool named = false;
  float shown = 1.0f;
};

/// Names asked ones, then allies, then the nearest few, without overlap. Sorts
/// by distance, farthest first.
void Settle(std::vector<Plate>& plates, const std::vector<ImVec4>& taken);

/// HUD areas to keep free of names.
std::vector<ImVec4> TakenBy(const Layout& layout, bool party);

/// enemy is the guild at war with the player's, rival_of the player's faction.
void DrawPlates(const std::vector<Figure>& figures, const Camera3D& camera,
                const std::map<uint32_t, Telegraph>& telegraphs,
                std::string_view enemy, uint32_t rival_of,
                const Noticed& noticed);

/// Room of a pennant over a figure, in pixels at a scale of 1.
inline constexpr float kPennant = 52.0f;

/// At a scale of 1.
inline constexpr float kPennantTall = 42.0f;
inline constexpr float kPennantWide = 2.0f * kFlagHalf * kPennantTall;

/// TraceFlag() with an outline. The tips are at the height of `at`.
void DrawPennant(ImDrawList* draw, ImVec2 at, const factions::Faction& faction,
                 float scale, float shown);

void DrawBubble(ImDrawList* draw, ImVec2 min, ImVec2 max, ImVec2 tip,
                bool pointed, ImFont* font, float size,
                const std::vector<std::string>& rows, float alpha);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_PLATES_H_
