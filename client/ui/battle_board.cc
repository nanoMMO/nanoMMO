#include "client/ui/battle_board.h"

#include <algorithm>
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
                 const factions::Faction& faction, bool lobbies) {
  const Fonts& fonts = GetFonts();
  const Color color = GetColor(faction.color());
  looks::Block(draw, {at.x + Ui(10.0f), at.y + Ui(3.0f)},
               {at.x + Ui(18.0f), at.y + Ui(39.0f)}, 550 + rank.faction,
               IM_COL32(color.r, color.g, color.b, 255));
  const std::string large = absl::StrCat(lobbies ? rank.waiting : rank.score);
  const float size = Ui(large.size() > 3 ? 28.0f : 34.0f);
  const ImVec2 extent = looks::Extent(fonts.title, size, large);
  looks::Write(draw, fonts.title, size,
               {at.x + Ui(24.0f), at.y + Ui(20.0f) - extent.y / 2.0f},
               looks::kBone, large);
  const float right = at.x + Ui(24.0f) + extent.x + Ui(8.0f);
  looks::Write(draw, fonts.bold, Ui(15.0f), {right, at.y + Ui(1.0f)},
               looks::kBone, NameOf(faction));
  const std::string under =
      lobbies ? std::string(ICON_FA_USERS)
              : absl::StrCat(ICON_FA_SKULL " ", rank.kills,
                             "   " ICON_FA_CHESS_ROOK " ", rank.towers);
  looks::Write(draw, fonts.text, Ui(14.0f), {right, at.y + Ui(20.0f)},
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

float DrawBattleBoard(const protocol::Battle& battle, const Content& content,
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
  const ImVec2 max{min.x + width, place.max.y};
  DrawPanel(draw, min, max, 1.0f);

  const bool lobbies = battle.lobby() > 0;
  const std::string name = LandName(Lands()[BattleLand()].name);
  const std::string title =
      lobbies ? absl::StrCat(absl::Substitute(Tr("$0 lobbies"), name), "  ",
                             TimeLeft(battle.lobby()))
              : absl::StrCat(name, "  ", TimeLeft(battle.left()));
  DrawTitle(draw, {(min.x + max.x) / 2.0f, min.y + Ui(2.0f)}, Ui(24.0f),
            title.c_str());

  const float line = min.y + Ui(36.0f);
  float left =
      min.x +
      (width - faction_width * static_cast<float>(ranked.size())) / 2.0f;
  for (const Rank& rank : ranked) {
    const factions::Faction& faction = factions.at(rank.faction);
    DrawFaction(draw, {left, line - Ui(2.0f)}, rank, faction, lobbies);
    left += faction_width;
  }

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
      looks::Block(draw, {from - Ui(3.0f), under + Ui(2.0f)},
                   {from + small * 0.6f, under + Ui(16.0f)}, 560 + id, mark);
      DrawShadowedText(draw, fonts.bold, small,
                       {from + small * 0.6f + Ui(8.0f), under}, colors::kPaper,
                       name);
      at += each;
    }
  }
  return max.y + Ui(10.0f);
}

float DrawWarBoard(const protocol::Guild& yours, uint32_t left,
                   const Box& place) {
  constexpr float kScore = 46.0f;
  constexpr float kName = 22.0f;
  constexpr ImU32 kFriends = IM_COL32(190, 222, 122, 255);
  constexpr ImU32 kFoes = IM_COL32(255, 122, 92, 255);
  const protocol::GuildWar& war = yours.war();
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const std::string ours = absl::StrCat(war.kills());
  const std::string theirs = absl::StrCat(war.enemy_kills());
  const float name =
      std::max(looks::Extent(fonts.bold, Ui(kName), yours.name()).x,
               looks::Extent(fonts.bold, Ui(kName), war.enemy()).x);
  const float score =
      std::max(looks::Extent(fonts.title, Ui(kScore), ours).x,
               looks::Extent(fonts.title, Ui(kScore), theirs).x);
  const float half = name + score + Ui(44.0f);
  const float middle = (place.min.x + place.max.x) / 2.0f;
  const ImVec2 min{middle - half, place.min.y};
  const ImVec2 max{middle + half, place.min.y + Ui(88.0f)};
  looks::Dusk(min, max, 0.7f);
  const std::string title = absl::StrCat(Tr("Guild war"), "  ", TimeLeft(left));
  const ImVec2 titled = looks::Extent(fonts.title, Ui(24.0f), title);
  looks::Write(draw, fonts.title, Ui(24.0f),
               {middle - titled.x / 2.0f, min.y + Ui(2.0f)}, looks::kOchre,
               title);
  const float line = min.y + Ui(58.0f);
  const auto write = [&](ImFont* font, float size, float x, float way,
                         ImU32 color, const std::string& text) {
    const ImVec2 extent = looks::Extent(font, Ui(size), text);
    looks::Write(draw, font, Ui(size),
                 {way < 0.0f ? x - extent.x : x, line - extent.y / 2.0f}, color,
                 text);
  };
  looks::Block(draw, {middle - Ui(2.0f), line - Ui(17.0f)},
               {middle + Ui(2.0f), line + Ui(17.0f)}, 571, looks::kWaiting);
  write(fonts.title, kScore, middle - Ui(12.0f), -1.0f, looks::kBone, ours);
  write(fonts.title, kScore, middle + Ui(12.0f), 1.0f, looks::kBone, theirs);
  write(fonts.bold, kName, middle - Ui(24.0f) - score, -1.0f, kFriends,
        yours.name());
  write(fonts.bold, kName, middle + Ui(24.0f) + score, 1.0f, kFoes,
        war.enemy());
  return max.y + Ui(10.0f);
}

}  // namespace nanommo
