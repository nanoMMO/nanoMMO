#ifndef NANOMMO_CLIENT_UI_CHAT_WINDOW_H_
#define NANOMMO_CLIENT_UI_CHAT_WINDOW_H_

#include <array>
#include <cstddef>
#include <deque>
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

/// Replaces "[]" with the name of the linked item.
std::string LinkedText(std::string_view text, const items::Stack& stack,
                       const ItemTable& items);

/// "[Meadows 12, -40]".
std::string MarkName(const protocol::Mark& mark);

/// Replaces "{}" with MarkName().
std::string MarkedText(std::string_view text, const protocol::Mark& mark);

class FieldHistory {
 public:
  static constexpr std::size_t kKept = 20;

  void Add(std::string line);

  /// Saves the current input for Down(). nullopt at the oldest line.
  std::optional<std::string> Up(std::string_view typing);

  std::optional<std::string> Down();

 private:
  std::deque<std::string> lines_;
  std::optional<std::size_t> at_;
  std::string draft_;
};

/// Completes the last word to the longest common prefix of the matches.
std::string Completed(std::string_view typed,
                      const std::vector<std::string>& commands,
                      const std::vector<std::string>& names);

enum class ChatTab { kAll, kGuild, kWhispers, kServer };
inline constexpr int kChatTabs = 4;

bool InTab(const protocol::Chat& line, ChatTab tab, bool events);

bool Mentions(const protocol::Chat& line, std::string_view name);

/// Where the answer to /help stands among the lines, which come and go.
class HelpSpot {
 public:
  void Ask() { asked_ = true; }

  /// Index of the line that follows it, lines.size() at the end. nullopt
  /// before Ask(), and once the line before it has been dropped.
  std::optional<std::size_t> In(const std::deque<protocol::Chat>& lines);

 private:
  bool asked_ = false;
  bool shown_ = false;
  /// Empty if it was asked for before the first line.
  protocol::Chat after_;
};

/// With the speaker, for the player's voice.
std::string SpokenLine(const protocol::Chat& line, const Content& content);

/// Chat window. Collapses into a button with an unread count.
class ChatWindow {
 public:
  explicit ChatWindow(bool open = true) : open_(open) {}

  bool open() const { return open_; }

  void set_game_master(bool game_master) { game_master_ = game_master; }
  /// The commands, after the last line that has come so far.
  void ShowHelp() { help_.Ask(); }

  void set_events(bool events) { events_ = events; }

  void set_names(std::vector<std::string> names) { names_ = std::move(names); }

  void set_you(std::string you) { you_ = std::move(you); }

  void set_times(bool times) { times_ = times; }

  bool TakeNamed() { return std::exchange(named_, false); }

  /// Points at scale 1.
  Vector2 kept_size() const;
  void Restore(Vector2 points);

  ChatTab tab() const { return tab_; }

  /// The player whose name was clicked, for a menu on them.
  std::optional<std::string> TakeNamedPlayer() {
    return std::exchange(picked_, std::nullopt);
  }

  /// Opens the window with `text` in the field, for the player to go on with.
  void Begin(std::string_view text);

  void set_emotes(std::vector<std::string> emotes) {
    emotes_ = std::move(emotes);
  }

  std::optional<std::string> Build(const std::deque<protocol::Chat>& lines,
                                   const Content& content, const Box& home,
                                   const Box& button);

  void Link(items::Stack stack, const ItemTable& items);

  /// Replaces the item name with "[]". nullopt if the name was edited out.
  std::optional<items::Stack> TakeLink(std::string& line);

  bool TakeMarkAsked() { return std::exchange(mark_asked_, false); }

  void Mark(const protocol::Mark& here);

  /// Replaces the mark's name with "{}". Returns false if it was edited out.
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
  HelpSpot help_;
  bool game_master_ = false;
  bool events_ = true;
  Vector2 size_{};
  std::optional<protocol::Chat> seen_;
  std::string whisperer_;
  std::array<char, kMaxChatLength + 1> typing_{};
  std::optional<items::Stack> link_;
  std::string link_name_;
  // Moves the cursor to the end after focusing, since ImGui selects all text.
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

  /// Remembers who whispered last and who named the player.
  void Listen(const std::deque<protocol::Chat>& lines);
  /// Opens the window on a click or with Enter.
  void BuildButton(const std::deque<protocol::Chat>& lines, const Box& button,
                   bool enter);
  /// Sizes the next window, which grows up from the lower left of `home`.
  Box PlaceWindow(const Box& home);
  /// `bare` for a window that isn't in use, with a shade behind the lines.
  void DrawLines(const std::deque<protocol::Chat>& lines,
                 const Content& content, const Box& place, bool bare);
  void DrawHelp();
  /// Returns what the player said, except for commands of the window.
  std::optional<std::string> BuildField(const Box& place, bool bare,
                                        bool enter);
  void DrawLine(const protocol::Chat& line, const Content& content);
  void Tabs(const std::deque<protocol::Chat>& lines);
  std::optional<std::string> picked_;

  void Fill(std::string_view text);
  std::vector<std::string> emotes_;

  static int Keys(ImGuiInputTextCallbackData* data);
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_CHAT_WINDOW_H_
