#ifndef NANOMMO_CLIENT_UI_GUILD_WINDOW_H_
#define NANOMMO_CLIENT_UI_GUILD_WINDOW_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// What a rank is called: Leader, Officer or Member.
const char* RankName(protocol::Rank rank);

/// How long a war has left, in minutes and seconds, such as 29:05.
std::string TimeLeft(uint32_t seconds);

/// Your guild, in a window G toggles, for founding one while in none, and once
/// in one showing its name, your rank and its war, with a field for officers
/// and the leader to invite someone by name.
class GuildWindow {
 public:
  bool* mutable_visible() { return &visible_; }
  bool visible() const { return visible_; }
  void Toggle() { visible_ = !visible_; }

  /// A guild asked you to join, which the window asks you about, open or not,
  /// until you answer or the invitation runs out.
  void Invited(protocol::GuildInvite invite);

  /// Draws a guild's invitation, if one came, and the window while open, for
  /// your character id. Right-clicking a member lists what your rank allows.
  /// Returns the ask, which the server does or refuses in chat.
  std::optional<protocol::GuildAction> Build(const protocol::Guild& yours,
                                             uint32_t you);

 private:
  std::optional<protocol::GuildAction> BuildQuestion();
  /// Asks the leader whether to disband the guild, for everyone in it.
  std::optional<protocol::GuildAction> BuildDisband(const std::string& guild);

  bool visible_ = false;
  /// The name of a guild to found: up to 24 letters, and the end.
  std::array<char, 25> name_{};
  /// The name of a player to ask in: up to 16 characters, and the end.
  std::array<char, 17> player_{};
  std::optional<protocol::GuildInvite> invite_;
  /// When it came, in ImGui's seconds.
  double invited_at_ = 0.0;
  bool disbanding_ = false;
  /// How long the war had left as its news came, in seconds, and when that
  /// was, in ImGui's seconds, which it counts down from.
  uint32_t war_left_ = 0;
  double war_news_at_ = 0.0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GUILD_WINDOW_H_
