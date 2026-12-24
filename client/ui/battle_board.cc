#include "client/ui/battle_board.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/guild_window.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kFactionWidth = 150.0f;

uint32_t CountOf(const google::protobuf::Map<uint32_t, uint32_t>& counts,
                 uint32_t faction) {
  const auto found = counts.find(faction);
  return found != counts.end() ? found->second : 0;
}

void DrawFaction(ImDrawList* draw, ImVec2 at, const Rank& rank,
                 const factions::Faction& faction, bool lobby) {
  const Fonts& fonts = GetFonts();
  const Color color = GetColor(faction.color());
  looks::Block(draw, {at.x + Ui(10.0f), at.y + Ui(3.0f)},
               {at.x + Ui(18.0f), at.y + Ui(39.0f)}, 550 + rank.faction,
               IM_COL32(color.r, color.g, color.b, 255));
  const std::string large = absl::StrCat(lobby ? rank.waiting : rank.score);
  const float size = Ui(large.size() > 3 ? 28.0f : 34.0f);
  const ImVec2 extent = looks::Extent(fonts.title, size, large);
  looks::Write(draw, fonts.title, size,
               {at.x + Ui(24.0f), at.y + Ui(20.0f) - extent.y / 2.0f},
               looks::kBone, large);
  const float right = at.x + Ui(24.0f) + extent.x + Ui(8.0f);
  looks::Write(draw, fonts.bold, Ui(17.0f), {right, at.y + Ui(1.0f)},
               looks::kBone, NameOf(faction));
  const std::string under =
      lobby ? std::string(ICON_FA_USERS)
            : absl::StrCat(ICON_FA_SKULL " ", rank.kills,
                           "   " ICON_FA_CHESS_ROOK " ", rank.towers);
  looks::Write(draw, fonts.text, Ui(15.0f), {right, at.y + Ui(21.0f)},
               looks::kWaiting, under);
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

void DrawBattleBoard(const protocol::Battle& battle, const Content& content,
                     const Box& place) {
  const std::map<uint32_t, factions::Faction>& factions = content.factions;
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Fonts& fonts = GetFonts();
  const std::vector<Rank> ranked = Ranked(battle, factions);
  const float factions_across =
      static_cast<float>(std::max<std::size_t>(ranked.size(), 2));
  const float faction_width = std::min(
      Ui(kFactionWidth), (place.max.x - place.min.x) / factions_across);
  const float width = faction_width * factions_across;
  const ImVec2 min{(place.min.x + place.max.x - width) / 2.0f, place.min.y};
  const bool lobby = battle.lobby() > 0;
  // The standards have no holders before the fight.
  const ImVec2 max{min.x + width, lobby ? min.y + Ui(84.0f) : place.max.y};
  looks::Dusk(min, max, 0.7f);

  const std::string name = LandName(Lands()[BattleLand()].name);
  const std::string title =
      lobby ? absl::StrCat(absl::Substitute(Tr("$0 lobby"), name), "  ",
                           TimeLeft(battle.lobby()))
            : absl::StrCat(name, "  ", TimeLeft(battle.left()));
  looks::Write(draw, fonts.title, Ui(27.0f),
               {min.x + Ui(10.0f), min.y + Ui(2.0f)}, looks::kOchre, title);

  const float line = min.y + Ui(36.0f);
  float left =
      min.x +
      (width - faction_width * static_cast<float>(ranked.size())) / 2.0f;
  for (const Rank& rank : ranked) {
    const factions::Faction& faction = factions.at(rank.faction);
    DrawFaction(draw, {left, line - Ui(2.0f)}, rank, faction, lobby);
    left += faction_width;
  }

  const std::vector<std::pair<uint32_t, uint32_t>> standards =
      Standards(battle, content.campus);
  if (!lobby && !standards.empty()) {
    const float small = Ui(15.0f);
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
      looks::Block(draw, {from - Ui(3.0f), under + Ui(2.0f)},
                   {from + small * 0.6f, under + Ui(16.0f)}, 560 + id, mark);
      looks::Write(draw, fonts.bold, small,
                   {from + small * 0.6f + Ui(8.0f), under}, looks::kBone, name);
      at += each;
    }
  }
}

void DrawWarBoard(const protocol::Guild& yours, uint32_t left,
                  const Box& place) {
  constexpr float kScore = 34.0f;
  constexpr float kName = 20.0f;
  constexpr float kRow = 34.0f;
  constexpr ImU32 kFriends = IM_COL32(190, 222, 122, 255);
  constexpr ImU32 kFoes = IM_COL32(255, 122, 92, 255);
  const protocol::GuildWar& war = yours.war();
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  struct Side {
    std::string score;
    const std::string& name;
    ImU32 color;
  };
  const std::array<Side, 2> sides{
      Side{absl::StrCat(war.kills()), yours.name(), kFriends},
      Side{absl::StrCat(war.enemy_kills()), war.enemy(), kFoes}};
  const std::string title = absl::StrCat(Tr("Guild war"), "  ", TimeLeft(left));
  float scores = 0.0f;
  float names = 0.0f;
  for (const Side& side : sides) {
    scores =
        std::max(scores, looks::Extent(fonts.title, Ui(kScore), side.score).x);
    names = std::max(names, looks::Extent(fonts.bold, Ui(kName), side.name).x);
  }
  const ImVec2 at{place.min.x + Ui(10.0f), place.min.y};
  const float across = std::max(scores + Ui(12.0f) + names,
                                looks::Extent(fonts.title, Ui(27.0f), title).x);
  looks::Dusk({place.min.x, at.y},
              {at.x + across + Ui(10.0f), at.y + Ui(36.0f + 2.0f * kRow)},
              0.7f);
  looks::Write(draw, fonts.title, Ui(27.0f), {at.x, at.y + Ui(2.0f)},
               looks::kOchre, title);
  float line = at.y + Ui(36.0f + kRow / 2.0f);
  for (const Side& side : sides) {
    const ImVec2 score = looks::Extent(fonts.title, Ui(kScore), side.score);
    looks::Write(draw, fonts.title, Ui(kScore),
                 {at.x + scores - score.x, line - score.y / 2.0f}, looks::kBone,
                 side.score);
    const ImVec2 name = looks::Extent(fonts.bold, Ui(kName), side.name);
    looks::Write(draw, fonts.bold, Ui(kName),
                 {at.x + scores + Ui(12.0f), line - name.y / 2.0f}, side.color,
                 side.name);
    line += Ui(kRow);
  }
}

}  // namespace nanommo
