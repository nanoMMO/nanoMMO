#include "client/ui/battle_board.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/guild_window.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/palette.h"
#include "client/ui/looks/plates.h"
#include "client/ui/theme.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kFactionWidth = 184.0f;

// Points of the title of a guild war and of a dungeon.
constexpr float kTitle = 38.0f;

uint32_t CountOf(const google::protobuf::Map<uint32_t, uint32_t>& counts,
                 uint32_t faction) {
  const auto found = counts.find(faction);
  return found != counts.end() ? found->second : 0;
}

// Text or an icon with the middle of the ink at `middle`. Returns the right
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

// Kills, towers and standards, with bars between them.
class Tally {
 public:
  Tally(const Rank& rank, float size)
      : size_(Ui(size)),
        counts_{{{absl::StrCat(rank.kills), ICON_FA_SKULL},
                 {absl::StrCat(rank.towers), ICON_FA_CHESS_ROOK},
                 {absl::StrCat(rank.standards), ICON_FA_FLAG}}} {}

  float Width() const {
    ImFont* font = GetFonts().text;
    float width = 2.0f * (2.0f * Ui(kToBar) + Ui(kBar));
    for (const auto& [number, icon] : counts_) {
      width += looks::Extent(font, size_, number).x + Ui(kToIcon) +
               looks::Extent(font, size_, icon).x;
    }
    return width;
  }

  void Draw(ImDrawList* draw, float left, float middle) const {
    ImFont* font = GetFonts().text;
    for (std::size_t i = 0; i < counts_.size(); ++i) {
      if (i > 0) {
        left += Ui(kToBar);
        draw->AddRectFilled({left, middle - 0.6f * size_},
                            {left + Ui(kBar), middle + 0.6f * size_},
                            looks::kWaiting);
        left += Ui(kBar) + Ui(kToBar);
      }
      const auto& [number, icon] = counts_[i];
      left = WriteOnLine(draw, font, size_, left, middle, looks::kBone, number);
      left = WriteOnLine(draw, font, size_, left + Ui(kToIcon), middle,
                         looks::kWaiting, icon);
    }
  }

 private:
  // Points.
  static constexpr float kToIcon = 4.0f;
  static constexpr float kToBar = 7.0f;
  static constexpr float kBar = 1.5f;

  float size_;
  std::array<std::pair<std::string, const char*>, 3> counts_;
};

// In the middle of a column between left and right, with smaller text in a
// narrow one.
void DrawColumn(ImDrawList* draw, float left, float right, float top,
                const Rank& rank, const factions::Faction& faction,
                bool lobby) {
  constexpr float kPennant = 0.86f;
  const Fonts& fonts = GetFonts();
  const std::string large = absl::StrCat(lobby ? rank.waiting : rank.score);
  const std::string name = NameOf(faction);
  const float cloth = Ui(looks::kPennantWide) * kPennant;
  const float gap = Ui(8.0f);
  float number = large.size() > 3 ? 28.0f : 34.0f;
  float letters = 17.0f;
  float small = 13.0f;
  const auto text = [&] {
    const float named = looks::Extent(fonts.bold, Ui(letters), name).x;
    return lobby ? named : std::max(named, Tally(rank, small).Width());
  };
  const auto count = [&] {
    return looks::Extent(fonts.title, Ui(number), large).x;
  };
  const float room = right - left - cloth - 4.0f * gap;
  if (const float wide = count() + text(); wide > room) {
    const float fits = std::max(room / wide, 0.5f);
    number *= fits;
    letters *= fits;
    small *= fits;
  }

  float at = (left + right - cloth - count() - text() - 2.0f * gap) / 2.0f;
  looks::DrawPennant(draw, {at + cloth / 2.0f, top + Ui(38.0f)}, faction,
                     kPennant);
  at += cloth + gap;
  at = WriteOnLine(draw, fonts.title, Ui(number), at, top + Ui(20.0f),
                   looks::kBone, large);
  const float middle = at + gap + text() / 2.0f;
  WriteOnLine(draw, fonts.bold, Ui(letters),
              middle - looks::Extent(fonts.bold, Ui(letters), name).x / 2.0f,
              top + Ui(lobby ? 20.0f : 10.0f), looks::kBone, name);
  if (!lobby) {
    const Tally tally(rank, small);
    tally.Draw(draw, middle - tally.Width() / 2.0f, top + Ui(31.0f));
  }
}

// Points of a row and what is in it, from the top.
constexpr float kRow = 62.0f;
constexpr float kRowName = 13.0f;
constexpr float kRowBar = 31.0f;
constexpr float kRowTally = 48.0f;

//   |\  Concordia            1240
//   | | ====================-----
//   |/  12 kills | 3 towers | 2 standards
void DrawRow(ImDrawList* draw, ImVec2 min, float right, const Rank& rank,
             const factions::Faction& faction, bool yours, bool lobby,
             float share) {
  constexpr float kPennant = 1.12f;
  const Fonts& fonts = GetFonts();
  const float cloth = Ui(looks::kPennantWide) * kPennant;
  const auto row = [&](float down) { return min.y + Ui(down); };
  looks::DrawPennant(draw, {min.x + cloth / 2.0f, row(kRow - 9.0f)}, faction,
                     kPennant);
  const float left = min.x + cloth + Ui(12.0f);
  const std::string score = absl::StrCat(lobby ? rank.waiting : rank.score);
  const float number = Ui(36.0f);
  WriteOnLine(draw, fonts.title, number,
              right - looks::Extent(fonts.title, number, score).x,
              row(kRowName), looks::kBone, score);
  WriteOnLine(draw, fonts.bold, Ui(24.0f), left, row(kRowName),
              yours ? looks::kOchre : looks::kBone, NameOf(faction));
  const Color color = GetColor(faction.color());
  looks::Meter(draw, {left, row(kRowBar) - Ui(4.0f)},
               {right, row(kRowBar) + Ui(4.0f)}, share, 720 + rank.faction,
               IM_COL32(color.r, color.g, color.b, 255));
  if (lobby) {
    // Translators: Under a number of players in the lobby of a battle.
    WriteOnLine(draw, fonts.text, Ui(17.0f), left, row(kRowTally),
                looks::kWaiting, Tr("in the lobby"));
  } else {
    Tally(rank, 17.0f).Draw(draw, left, row(kRowTally));
  }
}

void DrawColumns(ImDrawList* draw, const std::vector<Rank>& ranked,
                 const std::map<uint32_t, factions::Faction>& factions,
                 const std::string& title, bool lobby, const Box& place) {
  const auto across = static_cast<float>(ranked.size());
  const float column =
      std::min(Ui(kFactionWidth), (place.max.x - place.min.x) / across);
  const float middle = (place.min.x + place.max.x) / 2.0f;
  float left = middle - column * across / 2.0f;
  looks::Dusk({left, place.min.y}, {left + column * across, place.max.y}, 0.7f);
  ImFont* font = GetFonts().title;
  const float titled = looks::Extent(font, Ui(27.0f), title).x;
  looks::Write(draw, font, Ui(27.0f),
               {middle - titled / 2.0f, place.min.y - Ui(6.0f)}, looks::kOchre,
               title);
  for (const Rank& rank : ranked) {
    DrawColumn(draw, left, left + column, place.min.y + Ui(30.0f), rank,
               factions.at(rank.faction), lobby);
    left += column;
  }
}

struct Line {
  ImFont* font = nullptr;
  float size = 0.0f;
  ImU32 color = 0;
  std::string text;
};

// A line for each that `text` breaks into at `widest`.
void Wrap(const Line& text, float widest, std::vector<Line>& lines) {
  const char* at = text.text.c_str();
  const char* end = at + text.text.size();
  while (at < end) {
    const char* stop =
        text.font->CalcWordWrapPosition(text.size, at, end, widest);
    stop = stop == at ? end : stop;
    lines.push_back({.font = text.font,
                     .size = text.size,
                     .color = text.color,
                     .text = std::string(at, stop)});
    at = stop;
    while (at < end && *at == ' ') {
      ++at;
    }
  }
}

}  // namespace

std::string HoursLeft(uint32_t seconds) {
  return absl::StrFormat("%02d:%02d:%02d", seconds / 3600, seconds / 60 % 60,
                         seconds % 60);
}

std::vector<Rank> Ranked(
    const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions) {
  std::map<uint32_t, uint32_t> standards;
  for (const auto& [standard, holder] : battle.points()) {
    ++standards[holder];
  }
  std::vector<Rank> ranked;
  ranked.reserve(factions.size());
  for (const auto& [id, faction] : factions) {
    ranked.push_back({.faction = id,
                      .score = CountOf(battle.score(), id),
                      .kills = CountOf(battle.kills(), id),
                      .towers = CountOf(battle.towers(), id),
                      .standards = standards[id],
                      .waiting = CountOf(battle.waiting(), id)});
  }
  std::ranges::stable_sort(ranked, std::ranges::greater(), &Rank::score);
  return ranked;
}

void DrawBattleBoard(const protocol::Battle& battle, const Content& content,
                     uint32_t yours, const Box& place, bool touch) {
  const std::map<uint32_t, factions::Faction>& factions = content.factions;
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  ImFont* font = GetFonts().title;
  const std::vector<Rank> ranked = Ranked(battle, factions);
  const bool lobby = battle.lobby() > 0;
  const std::string land = LandName(Lands()[BattleLand()].name);
  const std::string name =
      lobby ? absl::Substitute(Tr("$0 lobby"), land) : land;
  const std::string clock = TimeLeft(lobby ? battle.lobby() : battle.left());
  if (touch) {
    DrawColumns(draw, ranked, factions, absl::StrCat(name, "  ", clock), lobby,
                place);
    return;
  }

  constexpr float kPad = 16.0f;
  constexpr float kWide = 372.0f;
  constexpr float kHead = 42.0f;
  const float right =
      std::min(place.min.x + Ui(kPad + kWide), place.max.x - Ui(kPad));
  looks::Dusk({place.min.x, place.min.y}, {right + Ui(kPad), place.max.y},
              0.7f);
  const float left = place.min.x + Ui(kPad);
  const float title = Ui(32.0f);
  const float middle = place.min.y + Ui(18.0f);
  WriteOnLine(draw, font, title, left, middle, looks::kOchre, name);
  WriteOnLine(draw, font, title, right - looks::Extent(font, title, clock).x,
              middle, looks::kOchre, clock);

  const auto count = [lobby](const Rank& rank) {
    return static_cast<float>(lobby ? rank.waiting : rank.score);
  };
  float most = 1.0f;
  for (const Rank& rank : ranked) {
    most = std::max(most, count(rank));
  }
  float top = place.min.y + Ui(kHead);
  for (const Rank& rank : ranked) {
    DrawRow(draw, {left, top}, right, rank, factions.at(rank.faction),
            rank.faction == yours, lobby, count(rank) / most);
    top += Ui(kRow);
  }
}

// Two names around "vs", their kills around crossed blades, and a bar that the
// guild ahead pushes back:
//
//   Night Watch  vs  Lake Company
//            12  x  9
//   ==================-----------
//              24:58
void DrawWarBoard(const protocol::Guild& yours, uint32_t left,
                  const Box& place) {
  constexpr float kPad = 16.0f;
  constexpr float kName = 28.0f;
  constexpr float kScore = 72.0f;
  constexpr float kVersus = 36.0f;
  constexpr float kClock = 32.0f;
  // From the middle to a name and to a score.
  constexpr float kToName = 30.0f;
  constexpr float kToScore = 34.0f;
  constexpr float kNarrowest = 130.0f;
  // Middles of the rows, from the top.
  constexpr float kNames = 16.0f;
  constexpr float kScores = 62.0f;
  constexpr float kBar = 105.0f;
  constexpr float kClocks = 130.0f;

  struct Side {
    std::string score;
    const std::string& name;
    ImU32 color;
    // Which way it goes from the middle.
    float way;
  };
  const protocol::GuildWar& war = yours.war();
  const std::array<Side, 2> sides{
      Side{absl::StrCat(war.kills()), yours.name(),
           looks::InSet(looks::kOurSide), -1.0f},
      Side{absl::StrCat(war.enemy_kills()), war.enemy(),
           looks::InSet(looks::kTheirSide), 1.0f}};
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetBackgroundDrawList();

  float name = Ui(kName);
  float half = Ui(kNarrowest);
  for (const Side& side : sides) {
    half = std::max(half,
                    Ui(kToName) + looks::Extent(fonts.bold, name, side.name).x);
  }
  // Long names shrink to the room.
  const float most = (place.max.x - place.min.x) / 2.0f - Ui(kPad);
  if (half > most) {
    name *= (most - Ui(kToName)) / (half - Ui(kToName));
    half = most;
  }
  const float middle = place.min.x + Ui(kPad) + half;
  const auto row = [&](float down) { return place.min.y + Ui(down); };
  looks::Dusk({place.min.x, place.min.y},
              {middle + half + Ui(kPad), place.max.y}, 0.7f);

  const auto write = [&](ImFont* font, float size, float way, float away,
                         float down, ImU32 color, const std::string& text) {
    const ImVec2 extent = looks::Extent(font, size, text);
    const float from = way < 0.0f ? -extent.x : 0.0f;
    looks::Write(draw, font, size,
                 {middle + way * away + from, row(down) - extent.y / 2.0f},
                 color, text);
  };
  for (const Side& side : sides) {
    write(fonts.bold, name, side.way, Ui(kToName), kNames, side.color,
          side.name);
    write(fonts.title, Ui(kScore), side.way, Ui(kToScore), kScores,
          looks::kBone, side.score);
  }
  const auto centred = [&](float size, float down, const std::string& text) {
    write(fonts.title, size, -1.0f,
          -looks::Extent(fonts.title, size, text).x / 2.0f, down, looks::kOchre,
          text);
  };
  // Translators: Between the names of two guilds at war, as in a match.
  centred(Ui(kVersus), kNames, Tr("vs"));
  centred(Ui(kClock), kClocks, TimeLeft(left));
  looks::DrawBlades(draw, {middle, row(kScores)}, Ui(38.0f), looks::kOchre);

  const uint32_t kills = war.kills() + war.enemy_kills();
  const float ours =
      kills > 0 ? static_cast<float>(war.kills()) / static_cast<float>(kills)
                : 0.5f;
  looks::Balance(draw, {middle - half, row(kBar) - Ui(5.0f)},
                 {middle + half, row(kBar) + Ui(5.0f)}, ours, 714,
                 looks::InSet(looks::kOurSide),
                 looks::InSet(looks::kTheirSide));
}

std::string ProgressOf(const dungeon::Stage& stage,
                       const protocol::Dungeon& dungeon) {
  const bool devices = stage.devices_size() > 0;
  const int all =
      devices ? stage.devices_size() : static_cast<int>(stage.count());
  if (all < 2) {
    return {};
  }
  const int done = devices ? std::popcount(dungeon.lit())
                           : static_cast<int>(dungeon.killed());
  return absl::StrCat(std::min(done, all), " / ", all);
}

void DrawDungeonBoard(const protocol::Dungeon& dungeon, const world::Land& land,
                      const Box& place) {
  constexpr float kTime = 60.0f;
  constexpr float kGoal = 26.0f;
  constexpr float kPad = 16.0f;
  constexpr float kWidest = 360.0f;
  const Fonts& fonts = GetFonts();
  std::vector<Line> lines{{.font = fonts.title,
                           .size = Ui(kTitle),
                           .color = looks::kOchre,
                           .text = LandName(land.name())},
                          {.font = fonts.bold,
                           .size = Ui(kTime),
                           .color = looks::kBone,
                           .text = HoursLeft(dungeon.left())}};
  Line goal{
      .font = fonts.bold, .size = Ui(kGoal), .color = looks::kBone, .text = {}};
  Line progress{.font = fonts.title,
                .size = Ui(kGoal),
                .color = looks::kOchre,
                .text = {}};
  const auto cleared = static_cast<int>(dungeon.cleared());
  if (cleared < land.stages_size()) {
    goal.text = GoalOf(land.stages(cleared));
    progress.text = ProgressOf(land.stages(cleared), dungeon);
  } else if (land.stages_size() > 0) {
    // Translators: On the board of a dungeon whose bosses are all defeated.
    goal.text = Tr("Cleared");
  }
  Wrap(goal, std::min(Ui(kWidest), place.max.x - place.min.x - 2 * Ui(kPad)),
       lines);
  if (!progress.text.empty()) {
    lines.push_back(progress);
  }

  // Of the widest time, which keeps the smoke still while the numbers change.
  float across = looks::Extent(fonts.bold, Ui(kTime), "00:00:00").x;
  float down = 0.0f;
  for (const Line& line : lines) {
    const ImVec2 size = looks::Extent(line.font, line.size, line.text);
    across = std::max(across, size.x);
    down += size.y;
  }
  across += 2.0f * Ui(kPad);
  looks::Dusk({place.min.x, place.min.y},
              {place.min.x + across, place.min.y + down + Ui(kPad)}, 0.7f);
  float top = place.min.y + Ui(kPad / 2.0f);
  for (const Line& line : lines) {
    const ImVec2 size = looks::Extent(line.font, line.size, line.text);
    looks::Write(ImGui::GetBackgroundDrawList(), line.font, line.size,
                 {place.min.x + (across - size.x) / 2.0f, top}, line.color,
                 line.text);
    top += size.y;
  }
}

}  // namespace nanommo
