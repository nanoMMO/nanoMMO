#ifndef NANOMMO_CLIENT_UI_CHAT_WINDOW_H_
#define NANOMMO_CLIENT_UI_CHAT_WINDOW_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "client/platform/touch.h"
#include "common/content/content.h"
#include "common/protocol/chat.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// What /g says. These give std::nullopt for a line that isn't their command.
std::optional<std::string> GuildLine(std::string_view typed);

std::optional<protocol::Whisper> WhisperLine(std::string_view typed);

std::optional<std::string> NearbyLine(std::string_view typed);

/// 100 for /roll alone.
std::optional<uint32_t> RollLine(std::string_view typed);

/// The emote's id, for a slash and its name, such as /wave.
std::optional<uint32_t> EmoteLine(
    std::string_view typed, const std::map<uint32_t, skills::Emote>& emotes);

/// With the linked item's name where the text has [].
std::string LinkedText(std::string_view text, const items::Stack& stack,
                       const ItemTable& items);

/// The mark's land and place, such as "[Meadows 12, -40]".
std::string MarkName(const protocol::Mark& mark);

/// With the marked place's name where the text has {}.
std::string MarkedText(std::string_view text, const protocol::Mark& mark);

std::optional<std::string> TradeName(std::string_view typed);

std::optional<std::string> WarName(std::string_view typed);

std::optional<protocol::PartyAction> PartyLine(std::string_view typed);

/// After /duel comes yes, no, yield or a player's name.
std::optional<protocol::DuelAction> DuelLine(std::string_view typed);

std::optional<protocol::Report> ReportLine(std::string_view typed);

/// In meters east and south, as the map has them.
std::optional<protocol::Position> TeleportPlace(std::string_view typed);

std::optional<protocol::Summon> SummonLine(std::string_view typed);

std::optional<protocol::Side> SideLine(std::string_view typed);

bool VanishLine(std::string_view typed);

bool ShieldLine(std::string_view typed);

/// The fight's minutes, the last number after /battle, or 0 without one.
std::optional<uint32_t> BattleMinutes(std::string_view typed);

/// The first of two numbers, or std::nullopt for the campus file's.
std::optional<uint32_t> LobbyMinutes(std::string_view typed);

/// Empty after /time auto, which gives the sky back to the clock.
std::optional<protocol::SetTime> TimeLine(std::string_view typed);

/// Empty after /weather auto, which gives the weather back to the forecast.
std::optional<protocol::SetWeather> WeatherLine(std::string_view typed);

/// Up to 30 m/s, toward a compass point or in degrees from north.
std::optional<protocol::SetWeather> WindLine(std::string_view typed);

std::optional<protocol::Give> GiveLine(std::string_view typed);

std::optional<uint32_t> GoldAmount(std::string_view typed);

std::optional<std::string> SkillName(std::string_view typed);

/// For 1 to 1440 minutes.
std::optional<protocol::Mute> MuteLine(std::string_view typed);

/// False for a line that isn't a game master's command.
bool GameMasterLine(std::string_view typed, protocol::Input& input);

/// False for a command the game doesn't know.
bool ChatLine(std::string_view typed, bool game_master, protocol::Input& input);

/// The lines a player sent, which Up and Down bring back, as a shell does.
class FieldHistory {
 public:
  static constexpr std::size_t kKept = 20;

  void Add(std::string line);

  /// Keeps what the player was typing for Down. std::nullopt at the oldest.
  std::optional<std::string> Up(std::string_view typing);

  std::optional<std::string> Down();

 private:
  std::deque<std::string> lines_;
  std::optional<std::size_t> at_;
  std::string draft_;
};

/// Finishes the last word as far as the words that start with it agree.
std::string Completed(std::string_view typed,
                      const std::vector<std::string>& commands,
                      const std::vector<std::string>& names);

enum class ChatTab { kAll, kGuild, kWhispers, kServer };
inline constexpr int kChatTabs = 4;

bool InTab(const protocol::Chat& line, ChatTab tab, bool events);

bool Mentions(const protocol::Chat& line, std::string_view name);

/// The chat, which folds into a button that counts the lines since.
class ChatWindow {
 public:
  explicit ChatWindow(bool open = true) : open_(open) {}

  bool open() const { return open_; }

  void set_game_master(bool game_master) { game_master_ = game_master; }
  void ShowHelp() { help_ = true; }

  void set_events(bool events) { events_ = events; }

  void set_names(std::vector<std::string> names) { names_ = std::move(names); }

  void set_you(std::string you) { you_ = std::move(you); }

  void set_times(bool times) { times_ = times; }

  bool TakeNamed() { return std::exchange(named_, false); }

  /// In points at a scale of one.
  Vector2 kept_size() const;
  void Restore(Vector2 points);

  ChatTab tab() const { return tab_; }

  struct Choice {
    std::string line;
    bool send = false;
  };
  enum class NameAction { kWhisper, kTrade, kDuel, kInvite, kReport };
  static Choice ChoiceFor(NameAction action, std::string_view name);
  void set_emotes(std::vector<std::string> emotes) {
    emotes_ = std::move(emotes);
  }

  /// Returns the line the player sends.
  std::optional<std::string> Build(const std::deque<protocol::Chat>& lines,
                                   const Content& content, const Box& home,
                                   const Box& button);

  bool TakeDesign() { return std::exchange(design_, false); }

  void Link(items::Stack stack, const ItemTable& items);

  /// Turns the item's name into [], or std::nullopt when it's been taken out.
  std::optional<items::Stack> TakeLink(std::string& line);

  bool TakeMarkAsked() { return std::exchange(mark_asked_, false); }

  void Mark(const protocol::Mark& here);

  /// Turns the place's name in the line into {}, for the server to fill.
  bool TakeMark(std::string& line);

  std::optional<protocol::Mark> TakePin() {
    return std::exchange(pin_, std::nullopt);
  }

  static std::size_t Unread(const std::deque<protocol::Chat>& lines,
                            const std::optional<protocol::Chat>& seen,
                            bool events = true);

 private:
  bool open_ = true;
  bool focus_ = false;
  bool help_ = false;
  bool design_ = false;
  bool game_master_ = false;
  bool events_ = true;
  Vector2 size_{};
  std::optional<protocol::Chat> seen_;
  // Who /r answers.
  std::string whisperer_;
  std::array<char, kMaxChatLength + 1> typing_{};
  std::optional<items::Stack> link_;
  std::string link_name_;
  // ImGui selects all the text of a field it focuses.
  bool to_end_ = false;
  bool mark_asked_ = false;
  std::string mark_name_;
  std::optional<protocol::Mark> pin_;
  FieldHistory history_;
  std::vector<std::string> names_;
  std::string you_;
  bool times_ = false;
  bool named_ = false;
  bool restore_ = false;
  bool typing_here_ = false;
  Vector2 least_{};
  ChatTab tab_ = ChatTab::kAll;
  std::array<std::optional<protocol::Chat>, kChatTabs> tab_seen_;
  std::array<bool, kChatTabs> tab_named_{};
  std::optional<protocol::Chat> heard_;
  bool listening_ = false;

  void DrawLine(const protocol::Chat& line, const Content& content);
  void Tabs(const std::deque<protocol::Chat>& lines);
  std::string picked_;
  std::optional<std::string> chosen_;

  void NameMenu();
  void Fill(std::string_view text);
  std::vector<std::string> emotes_;

  static int Keys(ImGuiInputTextCallbackData* data);
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CHAT_WINDOW_H_
