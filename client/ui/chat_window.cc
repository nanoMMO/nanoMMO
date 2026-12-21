#include "client/ui/chat_window.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <numbers>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "absl/strings/substitute.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/messages.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/bag_window.h"
#include "client/ui/events_window.h"
#include "client/ui/theme.h"
#include "common/content/items.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

// In points, at a scale of one.
constexpr float kButton = 23.0f;
constexpr float kRim = 4.0f;

constexpr ImVec4 kName{1.0f, 0.63f, 0.29f, 1.0f};
constexpr ImVec4 kServer{1.0f, 0.83f, 0.3f, 1.0f};
constexpr ImVec4 kGuild{0.45f, 0.9f, 0.45f, 1.0f};
constexpr ImVec4 kWhisper{1.0f, 0.5f, 0.8f, 1.0f};
constexpr ImVec4 kNearby{1.0f, 1.0f, 1.0f, 1.0f};
constexpr ImVec4 kEmote{0.62f, 0.62f, 0.62f, 1.0f};
constexpr ImVec4 kTime{0.5f, 0.5f, 0.5f, 1.0f};

// The tabs' names, in the order of ChatTab.
constexpr std::array<const char*, kChatTabs> kTabNames = {
    N_("All"), N_("Guild"), N_("Whispers"), N_("Server")};

// Where the text of a line has the item it links, which each reader names in
// their own language, and the place it marks.
constexpr std::string_view kLinkMark = "[]";
constexpr std::string_view kPlaceMark = "{}";

// What /help lists, which stays under the chat's lines until the next line
// is said, and for a game master, their commands under a heading of their own.
constexpr std::array<const char*, 16> kHelp = {
    N_("/design opens a window to design a skill of your own."),
    N_("/s and a line says it to the players nearby."),
    N_("/wave and the other emotes in the skills window show the players "
       "nearby what you do."),
    N_("/roll, or /roll and a number, rolls dice for the players nearby to "
       "see."),
    N_("/g and a line says it to your guild."),
    N_("/w, a name and a line whispers it to that player alone."),
    N_("/r and a line answers whoever whispered to you last."),
    N_("/trade and a name asks that player to trade."),
    N_("/duel and a name asks that player to duel."),
    N_("/invite and a name asks that player to join your party."),
    N_("/leave takes you out of your party."),
    N_("/war and a guild's name asks that guild to war."),
    N_("/report, a name and what they did tells the game masters."),
    N_("Shift and a click on an item in your bag puts it in the line."),
    N_("/loc, or a click on where you stand under the map, puts your place in "
       "the line, and a click on a place in the chat pins it on the map."),
    N_("/help shows these again."),
};
constexpr std::array<const char*, 16> kGameMasterHelp = {
    N_("/tp and two numbers takes you there."),
    N_("/summon and a name brings that player to you, or after to and another "
       "name, to that player."),
    N_("/side, a name, with and another name puts the first player in the "
       "faction of the second."),
    N_("/invisible hides you from monsters and players."),
    N_("/invincible keeps you from harm, or lets you be hurt again."),
    N_("/battle and minutes for the lobbies and the fight opens Campus "
       "Martius."),
    N_("/time and noon, an hour or auto sets the time of day."),
    N_("/weather and rain, storm or auto sets the weather."),
    N_("/wind and a speed and north or degrees turns the wind."),
    N_("/give and an item's name, with how many, puts it in your bag."),
    N_("/gold and a number gives you that much gold."),
    N_("/learn and a skill's name teaches it to you at once."),
    N_("/kick and a name sends that player out of the world."),
    N_("/mute, a name and minutes from 1 to 1440 keeps that player from "
       "talking."),
    N_("/ban and a name keeps that player's account from logging in."),
    N_("/unban and a name lets that player's account in again."),
};

// The commands Tab finishes after a slash, with the emotes, and the game
// masters' for one of them.
constexpr std::array<std::string_view, 14> kCommands = {
    "/design", "/s",      "/roll",  "/g",   "/w",      "/r",    "/trade",
    "/duel",   "/invite", "/leave", "/war", "/report", "/help", "/loc"};
constexpr std::array<std::string_view, 16> kGameMasterCommands = {
    "/tp",   "/summon",  "/side", "/invisible", "/invincible", "/battle",
    "/time", "/weather", "/wind", "/give",      "/gold",       "/learn",
    "/kick", "/mute",    "/ban",  "/unban"};

// The name after a command that takes a name alone, such as /kick, or
// std::nullopt for another line.
std::optional<std::string> NameAfter(std::string_view typed,
                                     std::string_view command) {
  const std::vector<std::string_view> parts =
      absl::StrSplit(typed, ' ', absl::SkipWhitespace());
  if (parts.size() != 2 || parts[0] != command) {
    return std::nullopt;
  }
  return std::string(parts[1]);
}

bool Same(const protocol::Chat& a, const protocol::Chat& b) {
  return a.SerializeAsString() == b.SerializeAsString();
}

// Who said the line: a player, by the name they gave, or an NPC, by its kind,
// in the language in use.
std::string SpeakerOf(const protocol::Chat& line, const Content& content) {
  if (line.npc() == 0) {
    return line.name();
  }
  const auto kind = content.npcs.kinds.find(line.npc());
  return kind != content.npcs.kinds.end() ? NameOf(kind->second)
                                          : Tr("something");
}

const items::Item* FindItem(const ItemTable& items, uint32_t id) {
  const auto found = items.by_id.find(id);
  return found != items.by_id.end() ? &found->second : nullptr;
}

// The name of the item in brackets, as a line shows its link.
std::string Bracketed(const ItemTable& items, const items::Stack& stack) {
  const items::Item* item = FindItem(items, stack.item());
  return absl::StrCat("[", item != nullptr ? NameOf(*item) : Tr("something"),
                      "]");
}

// The colour of the rarity of the stack, which its link draws in, cream for a
// common one as plain text is, then green, blue and purple.
ImU32 RarityColor(const ItemTable& items, const items::Stack& stack) {
  const items::Item* item = FindItem(items, stack.item());
  if (item == nullptr) {
    return colors::kMuted;
  }
  switch (RarityOf(*item, stack)) {
    case Rarity::kCommon:
      return colors::kPaper;
    case Rarity::kUncommon:
      return colors::kGood;
    case Rarity::kRare:
      return IM_COL32(96, 165, 255, 255);
    case Rarity::kEpic:
      return IM_COL32(196, 120, 255, 255);
  }
  return colors::kPaper;
}

// Draws a piece of a line after the one before it on the row, a space apart or
// touching it, or at the start of the next row when it would go past the
// right edge.
void Piece(std::string_view piece, bool spaced) {
  ImGui::SameLine(0.0f, spaced ? ImGui::CalcTextSize(" ").x : 0.0f);
  const std::string text(piece);
  if (ImGui::CalcTextSize(text.c_str()).x > ImGui::GetContentRegionAvail().x) {
    ImGui::NewLine();
  }
  ImGui::TextUnformatted(text.c_str());
}

// Draws the words of the text as pieces, wrapping as TextWrapped does.
void Words(std::string_view text, bool spaced) {
  for (std::string_view word : absl::StrSplit(text, ' ', absl::SkipEmpty())) {
    Piece(word, spaced);
    spaced = true;
  }
}

// Draws the text of a line after its speaker, with the link to the item where
// the text has [], or at its end when it has none, in brackets in the colour
// of its rarity, which shows the tooltip of the bag while the mouse is over it,
// and the place it marks where it has {}, likewise, in sky blue, which a click
// pins on the map. The words go one at a time, which keeps the names whole and
// in their places among them. Returns the mark when it was clicked.
std::optional<protocol::Mark> DrawLinked(std::string_view text,
                                         const protocol::Chat& line,
                                         const ItemTable& items) {
  std::string rest(text);
  if (line.has_item() && !rest.contains(kLinkMark)) {
    absl::StrAppend(&rest, " ", kLinkMark);
  }
  if (line.has_mark() && !rest.contains(kPlaceMark)) {
    absl::StrAppend(&rest, " ", kPlaceMark);
  }
  std::optional<protocol::Mark> clicked;
  std::string_view left = rest;
  bool spaced = true;
  while (!left.empty()) {
    const std::size_t link =
        line.has_item() ? left.find(kLinkMark) : std::string_view::npos;
    const std::size_t place =
        line.has_mark() ? left.find(kPlaceMark) : std::string_view::npos;
    const std::size_t at = std::min({link, place, left.size()});
    const std::string_view before = left.substr(0, at);
    Words(before, spaced);
    if (at == left.size()) {
      break;
    }
    const bool spaced_out = before.empty() || before.ends_with(' ');
    if (at == link) {
      ImGui::PushStyleColor(ImGuiCol_Text, RarityColor(items, line.item()));
      Piece(Bracketed(items, line.item()), spaced_out);
      ImGui::PopStyleColor();
      if (ImGui::IsItemHovered()) {
        StackTooltip(items, line.item());
      }
    } else {
      ImGui::PushStyleColor(ImGuiCol_Text, colors::kPin);
      Piece(MarkName(line.mark()), spaced_out);
      ImGui::PopStyleColor();
      if (ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SetTooltip("%s", Tr("Pin it on the map"));
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
          clicked = line.mark();
        }
      }
    }
    left = left.substr(at + 2);
    spaced = left.starts_with(' ');
  }
  return clicked;
}

}  // namespace

std::string MarkName(const protocol::Mark& mark) {
  const std::string land = mark.land() < Lands().size()
                               ? LandName(Lands()[mark.land()].name)
                               : Tr("somewhere");
  return absl::StrCat("[", land, " ", std::lround(mark.x()), ", ",
                      std::lround(mark.z()), "]");
}

std::string MarkedText(std::string_view text, const protocol::Mark& mark) {
  const std::size_t at = text.find(kPlaceMark);
  if (at == std::string_view::npos) {
    return absl::StrCat(text, " ", MarkName(mark));
  }
  return absl::StrCat(text.substr(0, at), MarkName(mark),
                      text.substr(at + kPlaceMark.size()));
}

std::string LinkedText(std::string_view text, const items::Stack& stack,
                       const ItemTable& items) {
  const std::size_t at = std::min(text.find(kLinkMark), text.size());
  return absl::StrCat(
      text.substr(0, at), Bracketed(items, stack),
      text.substr(std::min(at + kLinkMark.size(), text.size())));
}

std::optional<std::string> GuildLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/g ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  return std::string(typed.substr(kCommand.size()));
}

std::optional<protocol::Whisper> WhisperLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/w ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::pair<std::string_view, std::string_view> parts =
      absl::StrSplit(typed.substr(kCommand.size()), absl::MaxSplits(' ', 1));
  protocol::Whisper whisper;
  whisper.set_name(parts.first);
  whisper.set_text(parts.second);
  return whisper;
}

std::optional<std::string> NearbyLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/s ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  return std::string(typed.substr(kCommand.size()));
}

std::optional<uint32_t> RollLine(std::string_view typed) {
  if (typed == "/roll") {
    return 100;
  }
  uint32_t most = 0;
  constexpr std::string_view kCommand = "/roll ";
  if (!typed.starts_with(kCommand) ||
      !absl::SimpleAtoi(
          absl::StripAsciiWhitespace(typed.substr(kCommand.size())), &most)) {
    return std::nullopt;
  }
  // Zero is no roll, so the server hears a one, which it refuses.
  return std::max(most, 1u);
}

std::optional<uint32_t> EmoteLine(
    std::string_view typed, const std::map<uint32_t, skills::Emote>& emotes) {
  if (!typed.starts_with('/')) {
    return std::nullopt;
  }
  const std::string_view name = absl::StripAsciiWhitespace(typed.substr(1));
  for (const auto& [id, emote] : emotes) {
    if (emote.name() == name) {
      return id;
    }
  }
  return std::nullopt;
}

std::optional<std::string> TradeName(std::string_view typed) {
  constexpr std::string_view kCommand = "/trade ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  return std::string(typed.substr(kCommand.size()));
}

std::optional<std::string> WarName(std::string_view typed) {
  constexpr std::string_view kCommand = "/war ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  return std::string(typed.substr(kCommand.size()));
}

std::optional<protocol::Position> TeleportPlace(std::string_view typed) {
  constexpr std::string_view kCommand = "/tp ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  float x = 0.0f;
  float z = 0.0f;
  if (parts.size() != 2 || !absl::SimpleAtof(parts[0], &x) ||
      !absl::SimpleAtof(parts[1], &z) || !std::isfinite(x) ||
      !std::isfinite(z)) {
    return std::nullopt;
  }
  return ToProtocol({.x = x, .z = z});
}

std::optional<protocol::Summon> SummonLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/summon ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  if (parts.size() != 1 && (parts.size() != 3 || parts[1] != "to")) {
    return std::nullopt;
  }
  protocol::Summon summon;
  summon.set_name(parts[0]);
  if (parts.size() == 3) {
    summon.set_to(parts[2]);
  }
  return summon;
}

std::optional<protocol::Side> SideLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/side ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  if (parts.size() != 3 || parts[1] != "with") {
    return std::nullopt;
  }
  protocol::Side side;
  side.set_name(parts[0]);
  side.set_with(parts[2]);
  return side;
}

bool VanishLine(std::string_view typed) { return typed == "/invisible"; }

bool ShieldLine(std::string_view typed) { return typed == "/invincible"; }

std::optional<uint32_t> BattleMinutes(std::string_view typed) {
  if (typed == "/battle") {
    return 0;
  }
  constexpr std::string_view kCommand = "/battle ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  uint32_t lobby = 0;
  uint32_t minutes = 0;
  if (parts.empty() || parts.size() > 2 ||
      !absl::SimpleAtoi(parts.back(), &minutes) ||
      (parts.size() == 2 && !absl::SimpleAtoi(parts.front(), &lobby))) {
    return std::nullopt;
  }
  return minutes;
}

std::optional<uint32_t> LobbyMinutes(std::string_view typed) {
  constexpr std::string_view kCommand = "/battle ";
  if (!BattleMinutes(typed) || !typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  uint32_t lobby = 0;
  if (parts.size() != 2 || !absl::SimpleAtoi(parts.front(), &lobby)) {
    return std::nullopt;
  }
  return lobby;
}

std::optional<protocol::SetTime> TimeLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/time ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::string_view what = typed.substr(kCommand.size());
  protocol::SetTime time;
  float hour = 0.0f;
  if (what == "midnight") {
    time.set_day(0.0f);
  } else if (what == "sunrise") {
    time.set_day(0.25f);
  } else if (what == "noon") {
    time.set_day(0.5f);
  } else if (what == "sunset") {
    time.set_day(0.75f);
  } else if (absl::SimpleAtof(what, &hour) && hour >= 0.0f && hour <= 24.0f) {
    time.set_day(std::fmod(hour, 24.0f) / 24.0f);
  } else if (what != "auto") {
    return std::nullopt;
  }
  return time;
}

std::optional<protocol::SetWeather> WeatherLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/weather ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  protocol::SetWeather set;
  if (parts.size() == 1 && parts[0] == "auto") {
    return set;
  }
  protocol::Weather weather = protocol::WEATHER_CLEAR;
  float strength = 1.0f;
  if (parts.empty() || parts.size() > 2 ||
      !protocol::Weather_Parse(
          absl::StrCat("WEATHER_", absl::AsciiStrToUpper(parts[0])),
          &weather) ||
      (parts.size() == 2 && (!absl::SimpleAtof(parts[1], &strength) ||
                             strength < 0.0f || strength > 1.0f))) {
    return std::nullopt;
  }
  set.set_weather(weather);
  set.set_strength(strength);
  return set;
}

std::optional<protocol::SetWeather> WindLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/wind ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  float speed = 0.0f;
  float degrees = 0.0f;
  if (parts.size() != 2 || !absl::SimpleAtof(parts[0], &speed) ||
      speed < 0.0f || speed > 30.0f) {
    return std::nullopt;
  }
  if (parts[1] == "east") {
    degrees = 90.0f;
  } else if (parts[1] == "south") {
    degrees = 180.0f;
  } else if (parts[1] == "west") {
    degrees = 270.0f;
  } else if (parts[1] != "north" && (!absl::SimpleAtof(parts[1], &degrees) ||
                                     degrees < 0.0f || degrees > 360.0f)) {
    return std::nullopt;
  }
  const float turn = degrees * std::numbers::pi_v<float> / 180.0f;
  protocol::SetWeather set;
  set.mutable_wind()->set_x(speed * std::sin(turn));
  set.mutable_wind()->set_z(-speed * std::cos(turn));
  return set;
}

std::optional<protocol::Give> GiveLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/give ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  if (parts.empty()) {
    return std::nullopt;
  }
  protocol::Give give;
  uint32_t count = 0;
  if (parts.size() > 1 && absl::SimpleAtoi(parts.back(), &count)) {
    give.set_count(count);
    parts.pop_back();
  }
  give.set_item(absl::StrJoin(parts, " "));
  return give;
}

std::optional<uint32_t> GoldAmount(std::string_view typed) {
  constexpr std::string_view kCommand = "/gold ";
  uint32_t gold = 0;
  if (!typed.starts_with(kCommand) ||
      !absl::SimpleAtoi(typed.substr(kCommand.size()), &gold) || gold == 0) {
    return std::nullopt;
  }
  return gold;
}

std::optional<std::string> SkillName(std::string_view typed) {
  constexpr std::string_view kCommand = "/learn ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  if (parts.empty()) {
    return std::nullopt;
  }
  return absl::StrJoin(parts, " ");
}

std::optional<protocol::Mute> MuteLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/mute ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = absl::StrSplit(
      typed.substr(kCommand.size()), ' ', absl::SkipWhitespace());
  uint32_t minutes = 0;
  if (parts.size() != 2 || !absl::SimpleAtoi(parts[1], &minutes) ||
      minutes < 1 || minutes > 24 * 60) {
    return std::nullopt;
  }
  protocol::Mute mute;
  mute.set_name(parts[0]);
  mute.set_minutes(minutes);
  return mute;
}

bool GameMasterLine(std::string_view typed, protocol::Input& input) {
  if (std::optional<protocol::Position> place = TeleportPlace(typed)) {
    *input.mutable_teleport() = *std::move(place);
  } else if (std::optional<protocol::Summon> summon = SummonLine(typed)) {
    *input.mutable_summon() = *std::move(summon);
  } else if (std::optional<protocol::Side> side = SideLine(typed)) {
    *input.mutable_side() = *std::move(side);
  } else if (VanishLine(typed)) {
    input.set_vanish(true);
  } else if (ShieldLine(typed)) {
    input.set_invincible(true);
  } else if (const std::optional<uint32_t> minutes = BattleMinutes(typed)) {
    input.set_battle(*minutes);
    if (const std::optional<uint32_t> lobby = LobbyMinutes(typed)) {
      input.set_lobby(*lobby);
    }
  } else if (std::optional<protocol::SetTime> time = TimeLine(typed)) {
    *input.mutable_time() = *std::move(time);
  } else if (std::optional<protocol::SetWeather> weather = WeatherLine(typed)) {
    *input.mutable_weather() = *std::move(weather);
  } else if (std::optional<protocol::SetWeather> wind = WindLine(typed)) {
    *input.mutable_weather() = *std::move(wind);
  } else if (std::optional<protocol::Give> give = GiveLine(typed)) {
    *input.mutable_give() = *std::move(give);
  } else if (const std::optional<uint32_t> gold = GoldAmount(typed)) {
    input.set_gold(*gold);
  } else if (std::optional<std::string> skill = SkillName(typed)) {
    input.set_teach(*std::move(skill));
  } else if (std::optional<std::string> kicked = NameAfter(typed, "/kick")) {
    input.set_kick(*std::move(kicked));
  } else if (std::optional<protocol::Mute> mute = MuteLine(typed)) {
    *input.mutable_mute() = *std::move(mute);
  } else if (std::optional<std::string> banned = NameAfter(typed, "/ban")) {
    input.set_ban(*std::move(banned));
  } else if (std::optional<std::string> let_in = NameAfter(typed, "/unban")) {
    input.set_unban(*std::move(let_in));
  } else {
    return false;
  }
  return true;
}

bool ChatLine(std::string_view typed, bool game_master,
              protocol::Input& input) {
  if (const std::optional<std::string> to_guild = GuildLine(typed)) {
    input.mutable_guild()->set_say(*to_guild);
  } else if (std::optional<protocol::Whisper> whisper = WhisperLine(typed)) {
    *input.mutable_whisper() = *std::move(whisper);
  } else if (std::optional<std::string> nearby = NearbyLine(typed)) {
    input.set_nearby(*std::move(nearby));
  } else if (const std::optional<uint32_t> most = RollLine(typed)) {
    input.set_roll(*most);
  } else if (const std::optional<std::string> trader = TradeName(typed)) {
    input.mutable_trade()->set_ask(*trader);
  } else if (const std::optional<std::string> war = WarName(typed)) {
    input.mutable_guild()->set_war(*war);
  } else if (std::optional<protocol::DuelAction> duel = DuelLine(typed)) {
    *input.mutable_duel() = *std::move(duel);
  } else if (std::optional<protocol::PartyAction> party = PartyLine(typed)) {
    *input.mutable_party() = *std::move(party);
  } else if (std::optional<protocol::Report> report = ReportLine(typed)) {
    *input.mutable_report() = *std::move(report);
  } else if (!game_master || !GameMasterLine(typed, input)) {
    if (typed.starts_with('/')) {
      return false;
    }
    input.set_say(std::string(typed));
  }
  return true;
}

std::optional<protocol::DuelAction> DuelLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/duel ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::string_view what = typed.substr(kCommand.size());
  protocol::DuelAction action;
  if (what == "yes") {
    action.set_accept(true);
  } else if (what == "no") {
    action.set_decline(true);
  } else if (what == "yield") {
    action.set_yield(true);
  } else {
    action.set_ask(std::string(what));
  }
  return action;
}

std::optional<protocol::PartyAction> PartyLine(std::string_view typed) {
  protocol::PartyAction action;
  if (typed == "/leave") {
    action.set_leave(true);
  } else if (std::optional<std::string> name = NameAfter(typed, "/invite")) {
    action.set_invite(*std::move(name));
  } else {
    return std::nullopt;
  }
  return action;
}

std::optional<protocol::Report> ReportLine(std::string_view typed) {
  constexpr std::string_view kCommand = "/report ";
  if (!typed.starts_with(kCommand)) {
    return std::nullopt;
  }
  const std::pair<std::string_view, std::string_view> parts =
      absl::StrSplit(typed.substr(kCommand.size()), absl::MaxSplits(' ', 1));
  protocol::Report report;
  report.set_name(parts.first);
  report.set_reason(parts.second);
  return report;
}

void FieldHistory::Add(std::string line) {
  at_.reset();
  draft_.clear();
  if (!lines_.empty() && lines_.back() == line) {
    return;
  }
  lines_.push_back(std::move(line));
  if (lines_.size() > kKept) {
    lines_.pop_front();
  }
}

std::optional<std::string> FieldHistory::Up(std::string_view typing) {
  if (lines_.empty() || at_ == 0u) {
    return std::nullopt;
  }
  if (!at_) {
    draft_ = typing;
    at_ = lines_.size();
  }
  return lines_[--*at_];
}

std::optional<std::string> FieldHistory::Down() {
  if (!at_) {
    return std::nullopt;
  }
  if (++*at_ < lines_.size()) {
    return lines_[*at_];
  }
  at_.reset();
  return std::exchange(draft_, {});
}

std::string Completed(std::string_view typed,
                      const std::vector<std::string>& commands,
                      const std::vector<std::string>& names) {
  const std::size_t start = typed.rfind(' ') + 1;
  const std::string_view word = typed.substr(start);
  if (word.empty()) {
    return std::string(typed);
  }
  const bool command = start == 0 && word.starts_with('/');
  const std::vector<std::string>& words = command ? commands : names;
  std::vector<std::string_view> found;
  for (const std::string& candidate : words) {
    if (candidate.size() >= word.size() &&
        absl::EqualsIgnoreCase(candidate.substr(0, word.size()), word)) {
      found.push_back(candidate);
    }
  }
  if (found.empty()) {
    return std::string(typed);
  }
  // As far as they agree, which is all of the one there is.
  std::size_t agree = found.front().size();
  for (const std::string_view other : found) {
    std::size_t same = 0;
    while (same < std::min(agree, other.size()) &&
           absl::ascii_tolower(other[same]) ==
               absl::ascii_tolower(found.front()[same])) {
      ++same;
    }
    agree = same;
  }
  return absl::StrCat(typed.substr(0, start), found.front().substr(0, agree),
                      found.size() == 1 ? " " : "");
}

int ChatWindow::Keys(ImGuiInputTextCallbackData* data) {
  auto* chat = static_cast<ChatWindow*>(data->UserData);
  std::optional<std::string> now;
  if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory) {
    now = data->EventKey == ImGuiKey_UpArrow
              ? chat->history_.Up(
                    {data->Buf, static_cast<std::size_t>(data->BufTextLen)})
              : chat->history_.Down();
  } else if (data->EventFlag == ImGuiInputTextFlags_CallbackCompletion) {
    std::vector<std::string> commands(kCommands.begin(), kCommands.end());
    for (const std::string& emote : chat->emotes_) {
      commands.push_back(absl::StrCat("/", emote));
    }
    if (chat->game_master_) {
      commands.insert(commands.end(), kGameMasterCommands.begin(),
                      kGameMasterCommands.end());
    }
    now = Completed({data->Buf, static_cast<std::size_t>(data->BufTextLen)},
                    commands, chat->names_);
  }
  if (now) {
    data->DeleteChars(0, data->BufTextLen);
    data->InsertChars(0, now->c_str());
  }
  return 0;
}

ChatWindow::Choice ChatWindow::ChoiceFor(NameAction action,
                                         std::string_view name) {
  switch (action) {
    case NameAction::kWhisper:
      return {.line = absl::StrCat("/w ", name, " ")};
    case NameAction::kTrade:
      return {.line = absl::StrCat("/trade ", name), .send = true};
    case NameAction::kDuel:
      return {.line = absl::StrCat("/duel ", name), .send = true};
    case NameAction::kInvite:
      return {.line = absl::StrCat("/invite ", name), .send = true};
    case NameAction::kReport:
      return {.line = absl::StrCat("/report ", name, " ")};
  }
  return {};
}

void ChatWindow::Fill(std::string_view text) {
  const std::size_t length = std::min(text.size(), kMaxChatLength);
  typing_.fill('\0');
  text.copy(typing_.data(), length);
  focus_ = true;
  to_end_ = true;
}

void ChatWindow::NameMenu() {
  if (!ImGui::BeginPopup("##name")) {
    return;
  }
  ImGui::PushFont(GetFonts().bold, 0.0f);
  ImGui::TextUnformatted(picked_.c_str());
  ImGui::PopFont();
  ImGui::Separator();
  constexpr std::array<std::pair<NameAction, const char*>, 5> kActions = {{
      {NameAction::kWhisper, N_("Whisper")},
      {NameAction::kTrade, N_("Trade")},
      {NameAction::kDuel, N_("Ask to duel")},
      {NameAction::kInvite, N_("Invite to the party")},
      {NameAction::kReport, N_("Report")},
  }};
  for (const auto& [action, label] : kActions) {
    if (ImGui::MenuItem(Tr(label))) {
      Choice choice = ChoiceFor(action, picked_);
      if (choice.send) {
        chosen_ = std::move(choice.line);
      } else {
        Fill(choice.line);
      }
    }
  }
  ImGui::EndPopup();
}

bool InTab(const protocol::Chat& line, ChatTab tab, bool events) {
  if (IsEvent(line) && !line.refused()) {
    return events && (tab == ChatTab::kAll || tab == ChatTab::kServer);
  }
  switch (tab) {
    case ChatTab::kAll:
      return true;
    case ChatTab::kGuild:
      return line.channel() == protocol::CHANNEL_GUILD;
    case ChatTab::kWhispers:
      return line.channel() == protocol::CHANNEL_WHISPER;
    case ChatTab::kServer:
      // A server's sentence, but for what a player nearby does.
      return line.name().empty() && line.npc() == 0 &&
             line.channel() != protocol::CHANNEL_NEARBY;
  }
  return false;
}

bool Mentions(const protocol::Chat& line, std::string_view name) {
  if (name.empty() || line.earlier() || line.npc() != 0 ||
      line.name().empty() || absl::EqualsIgnoreCase(line.name(), name)) {
    return false;
  }
  const std::string text = absl::AsciiStrToLower(line.text());
  const std::string lower = absl::AsciiStrToLower(name);
  for (std::size_t at = text.find(lower); at != std::string::npos;
       at = text.find(lower, at + 1)) {
    const std::size_t after = at + lower.size();
    if ((at == 0 || !absl::ascii_isalnum(text[at - 1])) &&
        (after == text.size() || !absl::ascii_isalnum(text[after]))) {
      return true;
    }
  }
  return false;
}

Vector2 ChatWindow::kept_size() const {
  return {size_.x / Ui(1.0f), size_.y / Ui(1.0f)};
}

void ChatWindow::Restore(Vector2 points) {
  if (points.x > 0.0f && points.y > 0.0f) {
    size_ = {points.x * Ui(1.0f), points.y * Ui(1.0f)};
    restore_ = true;
  }
}

void ChatWindow::Tabs(const std::deque<protocol::Chat>& lines) {
  // In the row of the close button, from the left, as far as it.
  const ImVec2 corner = ImGui::GetWindowPos();
  const float padding = ImGui::GetStyle().WindowPadding.x;
  const float row = ImGui::GetFrameHeight();
  ImGui::SetCursorScreenPos(
      {corner.x + padding,
       corner.y + Ui(8.0f) + CloseSize() / 2.0f - row / 2.0f});
  ImGui::BeginChild(
      "##tab row",
      {ImGui::GetWindowWidth() - 2.0f * padding - CloseSize() - Ui(6.0f),
       row + Ui(2.0f)},
      ImGuiChildFlags_None,
      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
          ImGuiWindowFlags_NoBackground);
  ImGui::PushStyleVar(ImGuiStyleVar_TabBarBorderSize, 0.0f);
  if (!ImGui::BeginTabBar("##tabs", ImGuiTabBarFlags_FittingPolicyShrink)) {
    ImGui::PopStyleVar();
    ImGui::EndChild();
    return;
  }
  for (int index = 0; index < kChatTabs; ++index) {
    const ChatTab tab = static_cast<ChatTab>(index);
    // How many came since it was shown, from the newest back.
    std::size_t unread = 0;
    if (tab != tab_) {
      const std::optional<protocol::Chat>& seen = tab_seen_[index];
      for (const protocol::Chat& line : std::views::reverse(lines)) {
        if (seen && Same(line, *seen)) {
          break;
        }
        unread += InTab(line, tab, events_) ? 1 : 0;
      }
    }
    const std::string label = absl::StrCat(
        Tr(kTabNames[index]),
        unread == 0
            ? ""
            : absl::StrCat(" (", unread > 99 ? "99+" : std::to_string(unread),
                           ")"),
        "###tab", index);
    if (ImGui::BeginTabItem(label.c_str(), nullptr,
                            tab_named_[index]
                                ? ImGuiTabItemFlags_UnsavedDocument
                                : ImGuiTabItemFlags_None)) {
      tab_ = tab;
      ImGui::EndTabItem();
    }
  }
  ImGui::EndTabBar();
  ImGui::PopStyleVar();
  ImGui::EndChild();
  const int shown = static_cast<int>(tab_);
  tab_named_[shown] = false;
  if (!lines.empty()) {
    tab_seen_[shown] = lines.back();
  }
}

std::size_t ChatWindow::Unread(const std::deque<protocol::Chat>& lines,
                               const std::optional<protocol::Chat>& seen,
                               bool events) {
  // From the newest back to the one seen, or through them all, when that one
  // has gone off the top.
  std::size_t unread = 0;
  for (const protocol::Chat& line : std::views::reverse(lines)) {
    if (seen && Same(line, *seen)) {
      break;
    }
    if (events || line.refused() || !IsEvent(line)) {
      ++unread;
    }
  }
  return unread;
}

void ChatWindow::DrawLine(const protocol::Chat& line, const Content& content) {
  if (times_ && line.at() != 0) {
    ImGui::TextColored(
        kTime, "%s",
        absl::FormatTime("%H:%M", absl::FromUnixSeconds(line.at()),
                         absl::LocalTimeZone())
            .c_str());
    ImGui::SameLine();
  }
  // A server's sentence is translated as it's shown, as the rest is, and
  // what a player said is as they said it.
  const std::string text =
      line.has_message() ? Translated(line.message(), content) : line.text();
  // What a player nearby does, such as "Arthur waves.", is grey, with their
  // name in it.
  if (line.channel() == protocol::CHANNEL_NEARBY && line.name().empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, kEmote);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
    return;
  }
  // The guild's news from the server, such as who came online, is green
  // under the guild's mark, without a speaker.
  if (line.channel() == protocol::CHANNEL_GUILD && line.name().empty() &&
      line.npc() == 0) {
    ImGui::PushStyleColor(ImGuiCol_Text, kGuild);
    ImGui::PushFont(GetFonts().bold, 0.0f);
    ImGui::TextUnformatted(Tr("[Guild]"));
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
    return;
  }
  // The guild's lines are green, all of them, so they stand apart, while
  // whispers are pink and lines said nearby white.
  const bool guild = line.channel() == protocol::CHANNEL_GUILD;
  const bool whisper = line.channel() == protocol::CHANNEL_WHISPER;
  const bool nearby = line.channel() == protocol::CHANNEL_NEARBY;
  if (guild || whisper || nearby) {
    ImGui::PushStyleColor(ImGuiCol_Text,
                          guild ? kGuild : (whisper ? kWhisper : kNearby));
  }
  ImGui::PushFont(GetFonts().bold, 0.0f);
  const std::string speaker = SpeakerOf(line, content);
  if (guild) {
    ImGui::TextUnformatted(
        absl::Substitute(Tr("[Guild] $0:"), speaker).c_str());
  } else if (whisper && !line.to().empty()) {
    ImGui::TextUnformatted(absl::Substitute(Tr("To $0:"), line.to()).c_str());
  } else if (whisper) {
    ImGui::TextUnformatted(absl::Substitute(Tr("From $0:"), speaker).c_str());
  } else if (nearby) {
    ImGui::Text("%s:", speaker.c_str());
  } else {
    ImGui::TextColored(kName, "%s:", speaker.c_str());
  }
  ImGui::PopFont();
  // A click on a player's name, or a long press on a touch screen, opens a
  // menu of what to do with them.
  const std::string& who =
      whisper && !line.to().empty() ? line.to() : line.name();
  if (line.npc() == 0 && !who.empty() && who != you_ &&
      ImGui::IsItemHovered()) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    const ImGuiIO& io = ImGui::GetIO();
    constexpr float kLongPress = 0.5f;
    const bool long_press = io.MouseDownDuration[0] >= kLongPress &&
                            io.MouseDownDuration[0] - io.DeltaTime < kLongPress;
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) ||
        ImGui::IsMouseClicked(ImGuiMouseButton_Right) || long_press) {
      picked_ = who;
      ImGui::OpenPopup("##name");
    }
  }
  if (line.has_item() || line.has_mark()) {
    if (std::optional<protocol::Mark> mark =
            DrawLinked(text, line, content.items)) {
      pin_ = *std::move(mark);
    }
  } else {
    ImGui::SameLine();
    ImGui::TextWrapped("%s", text.c_str());
  }
  if (guild || whisper || nearby) {
    ImGui::PopStyleColor();
  }
}

std::optional<std::string> ChatWindow::Build(
    const std::deque<protocol::Chat>& lines, const Content& content,
    const Box& home, const Box& button) {
  for (const protocol::Chat& line : std::views::reverse(lines)) {
    if (line.channel() == protocol::CHANNEL_WHISPER && !line.name().empty() &&
        line.to().empty()) {
      whisperer_ = line.name();
      break;
    }
  }
  // The lines since the last frame with the player's name in them chime, and
  // mark the tabs out of view they show in. The first frame's are older.
  for (const protocol::Chat& line : std::views::reverse(lines)) {
    if (!listening_ || (heard_ && Same(line, *heard_))) {
      break;
    }
    if (!Mentions(line, you_)) {
      continue;
    }
    named_ = true;
    for (int index = 0; index < kChatTabs; ++index) {
      if (InTab(line, static_cast<ChatTab>(index), events_) &&
          (!open_ || static_cast<int>(tab_) != index)) {
        tab_named_[index] = true;
      }
    }
  }
  listening_ = true;
  if (!lines.empty()) {
    heard_ = lines.back();
  }
  const bool enter = !ImGui::GetIO().WantTextInput &&
                     ImGui::IsKeyPressed(ImGuiKey_Enter, false);
  if (!open_) {
    // A button in the corner, with how many lines are new on it.
    const float radius = Ui(kButton);
    // Room round the button, as far out as it stays in the corner, and above
    // and to the right of it for the count of new lines.
    const float room = Ui(kRim);
    ImGui::SetNextWindowPos({button.min.x, button.min.y}, ImGuiCond_Always);
    ImGui::SetNextWindowSize(
        {button.max.x - button.min.x, button.max.y - button.min.y});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
    ImGui::Begin("Chat closed", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                     ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar();
    const ImVec2 corner = ImGui::GetWindowPos();
    const ImVec2 centre{corner.x + room + radius, corner.y + Ui(6.0f) + radius};
    ImGui::SetCursorScreenPos({centre.x - radius, centre.y - radius});
    const bool clicked =
        ImGui::InvisibleButton("##open", {radius * 2.0f, radius * 2.0f});
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
      ImGui::SetTooltip("%s", Tr("Chat (Enter)"));
    }
    ImDrawList* draw = ImGui::GetWindowDrawList();
    DrawIconButton(draw, centre, radius, ICON_FA_COMMENTS, hovered);
    if (const std::size_t unread = Unread(lines, seen_, events_); unread > 0) {
      const std::string count = unread > 99 ? "99+" : std::to_string(unread);
      ImFont* bold = GetFonts().bold;
      const float size = Ui(13.0f);
      const ImVec2 count_extent =
          bold->CalcTextSizeA(size, FLT_MAX, 0.0f, count.c_str());
      const ImVec2 badge{centre.x + radius * 0.75f, centre.y - radius * 0.75f};
      const float badge_radius =
          std::max(Ui(9.0f), count_extent.x / 2.0f + Ui(4.0f));
      draw->AddCircleFilled(badge, badge_radius, colors::kEmber);
      draw->AddCircle(badge, badge_radius, colors::kNight, 0, Ui(1.5f));
      draw->AddText(
          bold, size,
          {badge.x - count_extent.x / 2.0f, badge.y - count_extent.y / 2.0f},
          colors::kNight, count.c_str());
    }
    FadeWhenLeftAlone();
    ImGui::End();
    if (clicked || enter) {
      open_ = true;
      focus_ = enter;
    }
    return std::nullopt;
  }

  const ImVec2 least{home.max.x - home.min.x, home.max.y - home.min.y};
  size_ = {std::max(size_.x, least.x), std::max(size_.y, least.y)};
  Box place{{home.min.x, home.max.y - size_.y},
            {home.min.x + size_.x, home.max.y}};
  ImGui::SetNextWindowPos({place.min.x, place.min.y}, ImGuiCond_Always);
  ImGui::SetNextWindowSize({size_.x, size_.y}, std::exchange(restore_, false)
                                                   ? ImGuiCond_Always
                                                   : ImGuiCond_Appearing);
  ImGui::SetNextWindowSizeConstraints(least, {least.x * 2.5f, least.y * 2.5f});
  // Quieter while nobody's using it, so that it doesn't hide the world.
  const bool using_it =
      ImGui::GetIO().WantTextInput ||
      ImGui::IsMouseHoveringRect({place.min.x, place.min.y},
                                 {place.max.x, place.max.y}, false);
  // Space presses the widget that ImGui's keyboard navigation is on, which
  // would open the field again after each line.
  bool open = true;
  // Untitled, as its tabs take the title's row, beside the close button.
  BeginPanel("##Chat", &open,
             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNavInputs |
                 ImGuiWindowFlags_NoFocusOnAppearing |
                 ImGuiWindowFlags_NoSavedSettings,
             using_it ? 0.94f : 0.25f);
  const ImVec2 at = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  size_ = {size.x, size.y};
  place = {{at.x, at.y}, {at.x + size.x, at.y + size.y}};

  Tabs(lines);
  ImGui::BeginChild("Lines", {0.0f, -ImGui::GetFrameHeightWithSpacing()});
  // A line with the player's name in it lights up, behind its text.
  ImDrawList* lines_draw = ImGui::GetWindowDrawList();
  lines_draw->ChannelsSplit(2);
  lines_draw->ChannelsSetCurrent(1);
  // The lines said before the player logged in, faded, under a rule that
  // says so, and a plain rule after them.
  bool earlier = false;
  for (const protocol::Chat& line : lines) {
    if (!InTab(line, tab_, events_)) {
      continue;
    }
    if (line.earlier() != earlier) {
      if (line.earlier()) {
        ImGui::SeparatorText(Tr("Earlier"));
      } else {
        ImGui::Separator();
      }
      earlier = line.earlier();
    }
    if (IsEvent(line)) {
      DrawEvent(line, content);
      continue;
    }
    const float top = ImGui::GetCursorScreenPos().y;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,
                        ImGui::GetStyle().Alpha * (earlier ? 0.55f : 1.0f));
    DrawLine(line, content);
    ImGui::PopStyleVar();
    if (Mentions(line, you_)) {
      const float bottom =
          ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y / 2;
      const float left = ImGui::GetWindowPos().x;
      lines_draw->ChannelsSetCurrent(0);
      lines_draw->AddRectFilled({left, top - Ui(1.0f)},
                                {left + ImGui::GetWindowWidth(), bottom},
                                Faded(colors::kGold, 0.22f), Ui(3.0f));
      lines_draw->ChannelsSetCurrent(1);
    }
  }
  if (help_) {
    ImGui::PushStyleColor(ImGuiCol_Text, kServer);
    for (const char* line : kHelp) {
      ImGui::TextWrapped("%s", Tr(line));
    }
    if (game_master_) {
      ImGui::Spacing();
      ImGui::TextUnformatted(Tr("For game masters"));
      for (const char* line : kGameMasterHelp) {
        ImGui::TextWrapped("%s", Tr(line));
      }
    }
    ImGui::PopStyleColor();
  }
  NameMenu();
  // Follow the newest line, unless the player has scrolled up to read.
  if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
    ImGui::SetScrollHereY(1.0f);
  }
  lines_draw->ChannelsMerge();
  ImGui::EndChild();

  if (enter || focus_) {
    ImGui::SetKeyboardFocusHere();
    focus_ = false;
  }
  const float cut = Ui(10.0f);
  const ImVec2 field{place.min.x, place.max.y - ImGui::GetFrameHeight()};
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  draw->PathLineTo(field);
  draw->PathLineTo({place.max.x, field.y});
  draw->PathLineTo({place.max.x, place.max.y - cut});
  draw->PathLineTo({place.max.x - cut, place.max.y});
  draw->PathLineTo({place.min.x + cut, place.max.y});
  draw->PathLineTo({place.min.x, place.max.y - cut});
  draw->PathFillConvex(Faded(IM_COL32_BLACK, using_it ? 0.5f : 0.3f));
  draw->AddLine(field, {place.max.x, field.y},
                Faded(colors::kBrass, using_it ? 0.9f : 0.5f), Ui(1.0f));
  draw->PopClipRect();
  ImGui::SetCursorScreenPos(field);
  ImGui::SetNextItemWidth(place.max.x - place.min.x);
  ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32_BLACK_TRANS);
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32_BLACK_TRANS);
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32_BLACK_TRANS);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
  std::optional<std::string> said;
  const bool entered = TextField("##say", "", typing_,
                                 ImGuiInputTextFlags_EnterReturnsTrue |
                                     ImGuiInputTextFlags_CallbackHistory |
                                     ImGuiInputTextFlags_CallbackCompletion,
                                 &ChatWindow::Keys, this);
  if (to_end_ && ImGui::IsItemActive()) {
    if (ImGuiInputTextState* state =
            ImGui::GetInputTextState(ImGui::GetItemID())) {
      state->ReloadUserBufAndMoveToEnd();
    }
    to_end_ = false;
  }
  ImGui::PopStyleVar();
  ImGui::PopStyleColor(3);
  if (entered && typing_[0] != '\0') {
    said = typing_.data();
    typing_.fill('\0');
    history_.Add(*said);
    help_ = *said == "/help";
    design_ = *said == "/design";
    mark_asked_ = *said == "/loc";
    if (help_ || design_ || mark_asked_) {
      said.reset();
    } else if (said->starts_with("/r ") && !whisperer_.empty()) {
      *said = absl::StrCat("/w ", whisperer_, " ", said->substr(3));
    }
  }
  EndPanel();
  open_ = open;
  if (!lines.empty()) {
    seen_ = lines.back();
  }
  if (!said && chosen_) {
    said = std::exchange(chosen_, std::nullopt);
  }
  return said;
}

void ChatWindow::Link(items::Stack stack, const ItemTable& items) {
  std::string typed = typing_.data();
  if (!typed.empty() && !typed.ends_with(' ')) {
    typed += ' ';
  }
  const std::string name = Bracketed(items, stack);
  typed += name;
  // The field can't take it once it's full.
  if (typed.size() > kMaxChatLength) {
    return;
  }
  typed.copy(typing_.data(), typed.size());
  typing_[typed.size()] = '\0';
  link_ = std::move(stack);
  link_name_ = name;
  open_ = true;
  focus_ = true;
  to_end_ = true;
}

void ChatWindow::Mark(const protocol::Mark& here) {
  std::string typed = typing_.data();
  // The one before, when there's one, goes, as a line marks one place.
  if (!mark_name_.empty()) {
    if (const std::size_t at = typed.find(mark_name_);
        at != std::string::npos) {
      typed.erase(at, mark_name_.size());
    }
  }
  if (!typed.empty() && !typed.ends_with(' ')) {
    typed += ' ';
  }
  const std::string name = MarkName(here);
  typed += name;
  if (typed.size() > kMaxChatLength) {
    return;
  }
  typed.copy(typing_.data(), typed.size());
  typing_[typed.size()] = '\0';
  mark_name_ = name;
  open_ = true;
  focus_ = true;
  to_end_ = true;
}

bool ChatWindow::TakeMark(std::string& line) {
  const std::string name = std::exchange(mark_name_, {});
  const std::size_t at = name.empty() ? std::string::npos : line.find(name);
  if (at == std::string::npos) {
    return false;
  }
  line.replace(at, name.size(), kPlaceMark);
  return true;
}

std::optional<items::Stack> ChatWindow::TakeLink(std::string& line) {
  std::optional<items::Stack> link = std::exchange(link_, std::nullopt);
  const std::size_t at = line.find(link_name_);
  if (!link || at == std::string::npos) {
    return std::nullopt;
  }
  line.replace(at, link_name_.size(), kLinkMark);
  return link;
}

}  // namespace nanommo
