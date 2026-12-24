#include "client/ui/battle_board.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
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
#include "client/ui/looks/plates.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kFactionWidth = 162.0f;

uint32_t CountOf(const google::protobuf::Map<uint32_t, uint32_t>& counts,
                 uint32_t faction) {
  const auto found = counts.find(faction);
  return found != counts.end() ? found->second : 0;
}

// Text or an icon with the middle of its ink at `middle`. Returns the right
// end.
float WriteOnLine(ImDrawList* draw, ImFont* font, float size, float left,
                  float middle, ImU32 color, const std::string& text) {
  unsigned int first = 0;
  ImTextCharFromUtf8(&first, text.c_str(), nullptr);
  const ImFontGlyph* glyph =
      font->GetFontBaked(size)->FindGlyph(static_cast<ImWchar>(first));
  looks::Write(draw, font, size,
               {left, middle - (glyph->Y0 + glyph->Y1) / 2.0f}, color, text);
  return left + looks::Extent(font, size, text).x;
}

// Kills and towers, on either side of a bar.
class Tally {
 public:
  explicit Tally(const Rank& rank)
      : kills_(absl::StrCat(rank.kills)), towers_(absl::StrCat(rank.towers)) {}

  float Width() const {
    ImFont* font = GetFonts().text;
    float width = 2.0f * (Ui(kToIcon) + Ui(kToBar)) + Ui(kBar);
    for (const std::string& piece :
         {kills_, std::string(ICON_FA_SKULL), towers_,
          std::string(ICON_FA_CHESS_ROOK)}) {
      width += looks::Extent(font, Ui(kSize), piece).x;
    }
    return width;
  }

  void Draw(ImDrawList* draw, float left, float middle) const {
    ImFont* font = GetFonts().text;
    const auto count = [&](const std::string& number, const char* icon) {
      left = WriteOnLine(draw, font, Ui(kSize), left, middle, looks::kBone,
                         number);
      left = WriteOnLine(draw, font, Ui(kSize), left + Ui(kToIcon), middle,
                         looks::kWaiting, icon);
    };
    count(kills_, ICON_FA_SKULL);
    left += Ui(kToBar);
    draw->AddRectFilled({left, middle - Ui(kBarHalf)},
                        {left + Ui(kBar), middle + Ui(kBarHalf)},
                        looks::kWaiting);
    left += Ui(kBar) + Ui(kToBar);
    count(towers_, ICON_FA_CHESS_ROOK);
  }

 private:
  static constexpr float kSize = 15.0f;
  static constexpr float kToIcon = 4.0f;
  static constexpr float kToBar = 7.0f;
  static constexpr float kBar = 1.5f;
  static constexpr float kBarHalf = 9.0f;

  std::string kills_;
  std::string towers_;
};

// In the middle of a column between left and right.
void DrawFaction(ImDrawList* draw, float left, float right, float top,
                 const Rank& rank, const factions::Faction& faction,
                 bool lobby) {
  constexpr float kPennant = 0.86f;
  const Fonts& fonts = GetFonts();
  const std::string large = absl::StrCat(lobby ? rank.waiting : rank.score);
  const float size = Ui(large.size() > 3 ? 28.0f : 34.0f);
  const std::string name = NameOf(faction);
  const Tally tally(rank);
  const float cloth = Ui(looks::kPennantWide) * kPennant;
  const float gap = Ui(9.0f);
  const ImVec2 count = looks::Extent(fonts.title, size, large);
  const float named = looks::Extent(fonts.bold, Ui(17.0f), name).x;
  const float text = lobby ? named : std::max(named, tally.Width());
  const float width = cloth + count.x + text + 2.0f * gap;
  float at = std::max(left, (left + right - width) / 2.0f);
  looks::DrawPennant(draw, {at + cloth / 2.0f, top + Ui(38.0f)}, faction,
                     kPennant, 1.0f);
  at += cloth + gap;
  WriteOnLine(draw, fonts.title, size, at, top + Ui(20.0f), looks::kBone,
              large);
  const float middle = at + count.x + gap + text / 2.0f;
  looks::Write(draw, fonts.bold, Ui(17.0f),
               {middle - named / 2.0f, top + Ui(lobby ? 10.0f : 0.0f)},
               looks::kBone, name);
  if (!lobby) {
    tally.Draw(draw, middle - tally.Width() / 2.0f, top + Ui(31.0f));
  }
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
  const ImVec2 max{min.x + width, place.max.y};
  looks::Dusk(min, max, 0.7f);

  const std::string name = LandName(Lands()[BattleLand()].name);
  const std::string title =
      lobby ? absl::StrCat(absl::Substitute(Tr("$0 lobby"), name), "  ",
                           TimeLeft(battle.lobby()))
            : absl::StrCat(name, "  ", TimeLeft(battle.left()));
  const float titled = looks::Extent(fonts.title, Ui(27.0f), title).x;
  looks::Write(draw, fonts.title, Ui(27.0f),
               {(min.x + max.x - titled) / 2.0f, min.y - Ui(6.0f)},
               looks::kOchre, title);

  float left =
      min.x +
      (width - faction_width * static_cast<float>(ranked.size())) / 2.0f;
  for (const Rank& rank : ranked) {
    DrawFaction(draw, left, left + faction_width, min.y + Ui(30.0f), rank,
                factions.at(rank.faction), lobby);
    left += faction_width;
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
