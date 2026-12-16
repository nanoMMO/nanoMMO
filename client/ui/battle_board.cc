#include "client/ui/battle_board.h"

#include <imgui.h>
#include <raylib.h>

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/guild_window.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"
#include "extras/IconsFontAwesome6.h"

namespace nanommo {

namespace {

// Each faction's place on the board's second line, in points at the
// interface's scale, when there's room for it.
constexpr float kFactionWidth = 150.0f;

// The count the map has for the faction, or 0 for one it hasn't got.
uint32_t CountOf(const google::protobuf::Map<uint32_t, uint32_t>& counts,
                 uint32_t faction) {
  const auto found = counts.find(faction);
  return found != counts.end() ? found->second : 0;
}

}  // namespace

std::vector<Rank> Ranked(
    const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions) {
  std::vector<Rank> ranked;
  ranked.reserve(factions.size());
  for (const auto& [id, faction] : factions) {
    ranked.push_back({.faction = id,
                      .score = CountOf(battle.score(), id),
                      .kills = CountOf(battle.kills(), id),
                      .towers = CountOf(battle.towers(), id),
                      .waiting = CountOf(battle.waiting(), id)});
  }
  // Stable, so that those level stay in the order of their ids.
  std::ranges::stable_sort(ranked, std::ranges::greater(), &Rank::score);
  return ranked;
}

std::vector<std::pair<uint32_t, uint32_t>> Standards(
    const protocol::Battle& battle, const campus::Campus& campus) {
  std::vector<std::pair<uint32_t, uint32_t>> standards;
  for (const campus::Point& point : campus.points()) {
    const auto held = battle.points().find(point.id());
    standards.emplace_back(point.id(),
                           held != battle.points().end() ? held->second : 0);
  }
  return standards;
}

float DrawBattleBoard(const protocol::Battle& battle, const Content& content,
                      const Box& place) {
  const std::map<uint32_t, factions::Faction>& factions = content.factions;
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Fonts& fonts = GetFonts();
  const std::vector<Rank> ranked = Ranked(battle, factions);
  // As wide as the factions, or the place, if it's narrower.
  const float factions_across =
      static_cast<float>(std::max<std::size_t>(ranked.size(), 2));
  const float faction_width = std::min(
      Ui(kFactionWidth), (place.max.x - place.min.x) / factions_across);
  const float width = faction_width * factions_across;
  const ImVec2 min{(place.min.x + place.max.x - width) / 2.0f, place.min.y};
  const ImVec2 max{min.x + width, place.max.y};
  DrawPanel(draw, min, max, 0.85f);

  // Its name, as the land's, and the time it has left, as a war's is.
  const bool lobbies = battle.lobby() > 0;
  const std::string name = LandName(Lands()[BattleLand()].name);
  const std::string title =
      lobbies ? absl::StrCat(absl::Substitute(Tr("$0 lobbies"), name), "  ",
                             TimeLeft(battle.lobby()))
              : absl::StrCat(name, "  ", TimeLeft(battle.left()));
  DrawTitle(draw, {(min.x + max.x) / 2.0f, min.y + Ui(6.0f)}, Ui(18.0f),
            title.c_str());

  // Each faction in its own place, its mark in its colour, and its score,
  // and under them, its kills and its towers standing, each by its icon.
  const float size = Ui(17.0f);
  const float line = min.y + Ui(36.0f);
  float left =
      min.x +
      (width - faction_width * static_cast<float>(ranked.size())) / 2.0f;
  for (const Rank& rank : ranked) {
    const factions::Faction& faction = factions.at(rank.faction);
    const Color color = GetColor(faction.color());
    const float radius = size * 0.3f;
    DrawDiamond(draw, {left + Ui(14.0f), line + size / 2.0f}, radius,
                IM_COL32(color.r, color.g, color.b, 255), colors::kShadow);
    const std::string text =
        lobbies ? std::string(NameOf(faction))
                : absl::StrCat(NameOf(faction), "  ", rank.score);
    DrawShadowedText(draw, fonts.bold, size, {left + Ui(26.0f), line},
                     colors::kPaper, text.c_str());
    const std::string under =
        lobbies ? absl::StrCat(ICON_FA_USERS " ", rank.waiting)
                : absl::StrCat(ICON_FA_SKULL " ", rank.kills,
                               "    " ICON_FA_CHESS_ROOK " ", rank.towers);
    DrawShadowedText(draw, fonts.text, Ui(13.0f),
                     {left + Ui(26.0f), line + Ui(22.0f)}, colors::kMuted,
                     under.c_str());
    left += faction_width;
  }

  // And each standard, its mark in the colour of the faction that holds it,
  // or muted while its warden does, in the width the factions take.
  const std::vector<std::pair<uint32_t, uint32_t>> standards =
      Standards(battle, content.campus);
  if (!standards.empty()) {
    const float small = Ui(14.0f);
    const float under = min.y + Ui(86.0f);
    const float each = width / static_cast<float>(standards.size());
    float at = min.x;
    for (const auto& [id, holder] : standards) {
      const campus::Point* point = PointOf(content.campus, id);
      const auto faction = factions.find(holder);
      ImU32 mark = colors::kMuted;
      if (faction != factions.end()) {
        const Color color = GetColor(faction->second.color());
        mark = IM_COL32(color.r, color.g, color.b, 255);
      }
      const char* name = NameOf(*point);
      const float named =
          small * 0.6f + Ui(8.0f) +
          fonts.bold->CalcTextSizeA(small, FLT_MAX, 0.0f, name).x;
      const float from = at + (each - named) / 2.0f;
      DrawDiamond(draw, {from + small * 0.3f, under + small / 2.0f},
                  small * 0.3f, mark, colors::kShadow);
      DrawShadowedText(draw, fonts.bold, small,
                       {from + small * 0.6f + Ui(8.0f), under}, colors::kPaper,
                       name);
      at += each;
    }
  }
  return max.y + Ui(10.0f);
}

}  // namespace nanommo
