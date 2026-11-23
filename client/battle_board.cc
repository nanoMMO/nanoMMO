#include "client/battle_board.h"

#include <imgui.h>
#include <raylib.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "client/guild_window.h"
#include "client/names.h"
#include "client/theme.h"
#include "terrain/lands.h"

namespace nanommo {

namespace {

// In points at the interface's scale: under the target's frame, where a
// boss's bar goes, as Campus Martius has no bosses.
constexpr float kTop = 146.0f;
constexpr float kHeight = 66.0f;
// Each faction's place on the board's second line.
constexpr float kFactionWidth = 150.0f;

}  // namespace

std::vector<std::pair<uint32_t, uint32_t>> Ranked(
    const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions) {
  std::vector<std::pair<uint32_t, uint32_t>> ranked;
  for (const auto& [id, faction] : factions) {
    const auto kills = battle.kills().find(id);
    ranked.emplace_back(id, kills != battle.kills().end() ? kills->second : 0);
  }
  // Stable, so that those level stay in the order of their ids.
  std::ranges::stable_sort(ranked, std::ranges::greater(),
                           &std::pair<uint32_t, uint32_t>::second);
  return ranked;
}

void DrawBattleBoard(const protocol::Battle& battle,
                     const std::map<uint32_t, factions::Faction>& factions) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Fonts& fonts = GetFonts();
  const std::vector<std::pair<uint32_t, uint32_t>> ranked =
      Ranked(battle, factions);
  const float width =
      Ui(kFactionWidth) *
      static_cast<float>(std::max<std::size_t>(ranked.size(), 2));
  const ImVec2 min{(ImGui::GetIO().DisplaySize.x - width) / 2.0f, Ui(kTop)};
  const ImVec2 max{min.x + width, min.y + Ui(kHeight)};
  DrawPanel(draw, min, max, 0.85f);

  // Its name, as the land's, and the time it has left, as a war's is.
  const std::string title = absl::StrCat(LandName(kLands[BattleLand()].name),
                                         "  ", TimeLeft(battle.left()));
  DrawTitle(draw, {(min.x + max.x) / 2.0f, min.y + Ui(6.0f)}, Ui(18.0f),
            title.c_str());

  // Each faction in its own place, its mark in its colour.
  const float size = Ui(17.0f);
  const float line = min.y + Ui(36.0f);
  float left =
      min.x +
      (width - Ui(kFactionWidth) * static_cast<float>(ranked.size())) / 2.0f;
  for (const auto& [id, kills] : ranked) {
    const factions::Faction& faction = factions.at(id);
    const Color color = GetColor(faction.color());
    const float radius = size * 0.3f;
    DrawDiamond(draw, {left + Ui(14.0f), line + size / 2.0f}, radius,
                IM_COL32(color.r, color.g, color.b, 255), colors::kShadow);
    const std::string text = absl::StrCat(NameOf(faction), "  ", kills);
    DrawShadowedText(draw, fonts.bold, size, {left + Ui(26.0f), line},
                     colors::kPaper, text.c_str());
    left += Ui(kFactionWidth);
  }
}

}  // namespace nanommo
