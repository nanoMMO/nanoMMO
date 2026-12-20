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

/// What a line typed in the chat says to the guild, when it starts with /g
/// and a space, even if that's nothing, which the server drops, or nothing at
/// all, for a line to the world.
std::optional<std::string> GuildLine(std::string_view typed);

/// Who a line typed in the chat whispers to and what, when it starts with /w,
/// a space and a name, or nothing, for any other line.
std::optional<protocol::Whisper> WhisperLine(std::string_view typed);

std::optional<std::string> NearbyLine(std::string_view typed);

/// The most a line typed in the chat asks the server to roll up to, when it's
/// /roll, for 100, or /roll and a number, or std::nullopt for another line.
std::optional<uint32_t> RollLine(std::string_view typed);

/// The emote a line typed in the chat strikes, by its id, when it's a slash and
/// the name of one of the emotes, such as /wave, or std::nullopt for another
/// line.
std::optional<uint32_t> EmoteLine(
    std::string_view typed, const std::map<uint32_t, skills::Emote>& emotes);

/// The text of a line with the item it links named in brackets where the text
/// has [], or at its end when it has none, as a speech bubble shows it.
std::string LinkedText(std::string_view text, const items::Stack& stack,
                       const ItemTable& items);

/// A mark as a line shows it, its land and place in brackets, "[Meadows 12,
/// -40]", in the language in use.
std::string MarkName(const protocol::Mark& mark);

/// The text of a line with the place it marks named in brackets where the
/// text has {}, or at its end when it has none, as a speech bubble shows it.
std::string MarkedText(std::string_view text, const protocol::Mark& mark);

/// Who a line typed in the chat asks to trade with, by their name, when it
/// starts with /trade and a space, or nothing, for any other line.
std::optional<std::string> TradeName(std::string_view typed);

/// The guild a line typed in the chat asks to war, by its name, when it starts
/// with /war and a space, or nothing, for any other line.
std::optional<std::string> WarName(std::string_view typed);

/// What a line typed in the chat does about a party, when it's /invite and a
/// name, which asks that player to join, or /leave. Nothing, for any other
/// line.
std::optional<protocol::PartyAction> PartyLine(std::string_view typed);

/// What a line typed in the chat does about a duel, when it starts with /duel
/// and a space: yes or no to the one who asked, yield, or, with a name, asks
/// that player. Nothing, for any other line.
std::optional<protocol::DuelAction> DuelLine(std::string_view typed);

/// Who a typed /report line reports, by the name after it, and what they did,
/// in the words after that, or std::nullopt for another line. The server checks
/// the words, which keeps a report missing them from going to the world.
std::optional<protocol::Report> ReportLine(std::string_view typed);

/// Where a line typed in the chat asks to be taken, when it's /tp and two
/// numbers, east and south in metres, as the map has them in its corner.
/// Nothing, for any other line.
std::optional<protocol::Position> TeleportPlace(std::string_view typed);

std::optional<protocol::Summon> SummonLine(std::string_view typed);

std::optional<protocol::Side> SideLine(std::string_view typed);

/// Whether a line typed in the chat is /invisible, which hides a game master
/// from the monsters and the players, and shows them again.
bool VanishLine(std::string_view typed);

/// Whether a line typed in the chat is /invincible, which lets a game master
/// be hurt again, or not.
bool ShieldLine(std::string_view typed);

/// For how many minutes a line typed in the chat opens Campus Martius's fight,
/// when it's /battle and a number, or the second of two after the lobbies',
/// or 0 for as long as it usually is, after /battle alone. Nothing, for any
/// other line.
std::optional<uint32_t> BattleMinutes(std::string_view typed);

/// For how many minutes a /battle line with two numbers opens Campus
/// Martius's lobbies before its fight, the first, where 0 means none.
/// std::nullopt for a line with one number or none, which keeps the campus
/// file's.
std::optional<uint32_t> LobbyMinutes(std::string_view typed);

/// The time of day a typed /time line pins, as midnight, sunrise, noon, sunset
/// or an hour from 0 to 24, or none after /time auto, which hands the sky back
/// to the clock. std::nullopt for other lines.
std::optional<protocol::SetTime> TimeLine(std::string_view typed);

/// The weather a typed /weather line pins, as a kind such as rain or storm with
/// a strength from 0 to 1, or none after /weather auto, which hands weather and
/// wind back to the forecast. std::nullopt for other lines.
std::optional<protocol::SetWeather> WeatherLine(std::string_view typed);

/// The wind a line typed in the chat pins, when it's /wind, a speed up to 30
/// metres a second, and where it blows to, north, east, south, west or in
/// degrees from north. Nothing, for any other line.
std::optional<protocol::SetWeather> WindLine(std::string_view typed);

std::optional<protocol::Give> GiveLine(std::string_view typed);

std::optional<uint32_t> GoldAmount(std::string_view typed);

std::optional<std::string> SkillName(std::string_view typed);

/// Who a typed /mute line keeps from talking, and for how many minutes, from 1
/// to 1440, or std::nullopt for another line.
std::optional<protocol::Mute> MuteLine(std::string_view typed);

/// Puts what a line typed in the chat asks a game master's client to do into
/// the input, and says whether it was one of their commands. A player who
/// isn't a game master has none, and their line is said as it is.
bool GameMasterLine(std::string_view typed, protocol::Input& input);

/// Puts what a line typed in the chat asks for into the input, which is a
/// command such as /guild or /duel, a game master's command from one, or a
/// line to say. False for a command the game doesn't know.
bool ChatLine(std::string_view typed, bool game_master, protocol::Input& input);

/// The lines a player sent, the newest last, which Up and Down bring back
/// into the field, as a shell does.
class FieldHistory {
 public:
  /// How many lines it keeps.
  static constexpr std::size_t kKept = 20;

  /// A line sent, which also ends going through the older ones.
  void Add(std::string line);

  /// The line before the one in the field, with what the player was typing
  /// kept for Down to bring back, or std::nullopt at the oldest.
  std::optional<std::string> Up(std::string_view typing);

  /// The line after the one in the field, or what the player was typing once
  /// past the newest, or std::nullopt when they haven't gone up.
  std::optional<std::string> Down();

 private:
  std::deque<std::string> lines_;
  // Which line the field has, while the player goes through them.
  std::optional<std::size_t> at_;
  std::string draft_;
};

/// The field with its last word finished from the words, the commands for the
/// first word when it starts with a slash, and the names otherwise, in any
/// case, with a space after a word that only one of them starts with. With
/// more than one, it goes as far as they agree, and with none it stays.
std::string Completed(std::string_view typed,
                      const std::vector<std::string>& commands,
                      const std::vector<std::string>& names);

/// The chat's tabs: all the lines, the guild's, whispers and the server's own.
enum class ChatTab { kAll, kGuild, kWhispers, kServer };
inline constexpr int kChatTabs = 4;

/// Whether the line shows in the tab, where a game event shows with events
/// alone.
bool InTab(const protocol::Chat& line, ChatTab tab, bool events);

/// Whether another player's line has the name in it as a word, in any case.
bool Mentions(const protocol::Chat& line, std::string_view name);

/// What's said in the world, in the bottom left, over a field to type in,
/// which Enter goes to. Its close button folds it into a button, which says
/// how many lines have come since, and which, or Enter, opens it again.
class ChatWindow {
 public:
  /// Open at first, or closed, as on a touch screen, which has little room.
  explicit ChatWindow(bool open = true) : open_(open) {}

  bool open() const { return open_; }

  /// With the game masters' commands in /help, or without.
  void set_game_master(bool game_master) { game_master_ = game_master; }
  void ShowHelp() { help_ = true; }

  /// With the game's events among the lines, or without, while they have a
  /// window of their own.
  void set_events(bool events) { events_ = events; }

  /// The names Tab finishes in the field, the players nearby and the guild's,
  /// and the emotes, which it finishes after a slash with the commands.
  void set_names(std::vector<std::string> names) { names_ = std::move(names); }

  /// The player's own name, which the menu on names leaves out, and which
  /// lights up a line it's in.
  void set_you(std::string you) { you_ = std::move(you); }

  /// With the time of each line before it, or without.
  void set_times(bool times) { times_ = times; }

  /// Whether a line with the player's name in it came since this was last
  /// asked, for its chime.
  bool TakeNamed() { return std::exchange(named_, false); }

  /// The size the chat was left at, in points at a scale of one, which a
  /// restored one starts at, once, when it's more than its least.
  Vector2 kept_size() const;
  void Restore(Vector2 points);

  ChatTab tab() const { return tab_; }

  /// The line a choice in the menu on a name in the chat makes, such as
  /// "/trade Morgan", or "/w Morgan " for the field when it needs more words,
  /// with whether it goes at once.
  struct Choice {
    std::string line;
    bool send = false;
  };
  enum class NameAction { kWhisper, kTrade, kDuel, kInvite, kReport };
  static Choice ChoiceFor(NameAction action, std::string_view name);
  void set_emotes(std::vector<std::string> emotes) {
    emotes_ = std::move(emotes);
  }

  /// Draws the lines in their place, or the button in its own while closed,
  /// with server sentences and content names in the language in use. Returns
  /// what the player sends with Enter.
  std::optional<std::string> Build(const std::deque<protocol::Chat>& lines,
                                   const Content& content, const Box& home,
                                   const Box& button);

  /// Whether the player has typed /design since this was last asked.
  bool TakeDesign() { return std::exchange(design_, false); }

  /// Puts the name of the item in brackets at the end of the field, in the
  /// language in use, and opens the chat with the field focused, for the line
  /// to link the stack. A newer link takes the place of the one before.
  void Link(items::Stack stack, const ItemTable& items);

  /// The stack the line links, with its name in brackets turned into [] for
  /// the readers to name in their own language, once. Nothing when the player
  /// took the name out of the line before sending it.
  std::optional<items::Stack> TakeLink(std::string& line);

  /// Whether the player typed /loc since this was last asked, which asks for
  /// Mark with where they stand.
  bool TakeMarkAsked() { return std::exchange(mark_asked_, false); }

  /// Puts where the player stands in brackets at the end of the field, as
  /// Link does an item, for the line to mark it.
  void Mark(const protocol::Mark& here);

  /// Whether the line marks where the player stands, with its name in
  /// brackets turned into {} for the server to fill, once.
  bool TakeMark(std::string& line);

  /// The mark of a line the player clicked, to pin on the map, once.
  std::optional<protocol::Mark> TakePin() {
    return std::exchange(pin_, std::nullopt);
  }

  /// How many of the lines came after the last one seen while it was open,
  /// with the game's events or without them.
  static std::size_t Unread(const std::deque<protocol::Chat>& lines,
                            const std::optional<protocol::Chat>& seen,
                            bool events = true);

 private:
  bool open_ = true;
  // Opened with Enter, so the field takes the keys at once.
  bool focus_ = false;
  // After /help, its lines show under the chat's, until the next line.
  bool help_ = false;
  bool design_ = false;
  bool game_master_ = false;
  bool events_ = true;
  Vector2 size_{};
  // The newest line while it was last open.
  std::optional<protocol::Chat> seen_;
  // Who whispered last, which /r answers, after their line has gone off the
  // top too.
  std::string whisperer_;
  // One more for the zero at the end.
  std::array<char, kMaxChatLength + 1> typing_{};
  // What the field links, and its name in brackets, as the field shows it.
  std::optional<items::Stack> link_;
  std::string link_name_;
  // Whether to move to the end of the field once it's focused, which would
  // otherwise have all of its text selected after a link.
  bool to_end_ = false;
  bool mark_asked_ = false;
  std::string mark_name_;
  std::optional<protocol::Mark> pin_;
  FieldHistory history_;
  std::vector<std::string> names_;
  std::string you_;
  bool times_ = false;
  bool named_ = false;
  // Whether Restore has a size for the window to start at.
  bool restore_ = false;
  ChatTab tab_ = ChatTab::kAll;
  // The newest line while each tab was last shown, and whether a line with
  // the player's name came into it since.
  std::array<std::optional<protocol::Chat>, kChatTabs> tab_seen_;
  std::array<bool, kChatTabs> tab_named_{};
  // The newest line looked through for the player's name.
  std::optional<protocol::Chat> heard_;
  bool listening_ = false;

  // Draws a line that isn't a game event.
  void DrawLine(const protocol::Chat& line, const Content& content);
  // The tabs over the lines, with how many lines came into each since it was
  // shown.
  void Tabs(const std::deque<protocol::Chat>& lines);
  // Whose name the menu is open on, and the line its choice sends.
  std::string picked_;
  std::optional<std::string> chosen_;

  // Draws the menu on a name while it's open.
  void NameMenu();
  // Puts the text in the field, with the cursor at its end.
  void Fill(std::string_view text);
  std::vector<std::string> emotes_;

  // ImGui's call from the field for Up, Down and Tab.
  static int Keys(ImGuiInputTextCallbackData* data);
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CHAT_WINDOW_H_
