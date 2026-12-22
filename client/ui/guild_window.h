#ifndef NANOMMO_CLIENT_UI_GUILD_WINDOW_H_
#define NANOMMO_CLIENT_UI_GUILD_WINDOW_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "client/ui/game_menu.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

const char* RankName(protocol::Rank rank);

/// As minutes and seconds, such as 29:05.
std::string TimeLeft(uint32_t seconds);

/// Your guild, or a form to found one.
class GuildWindow {
 public:
  void Invited(protocol::GuildInvite invite);

  /// The question when a guild asks the player in, with their answer.
  std::optional<protocol::GuildAction> BuildQuestion();

  /// As a part of a tab of the game menu. Returns what the player asks for,
  /// which the server does or refuses.
  std::optional<protocol::GuildAction> BuildPage(const MenuPage& page,
                                                 const protocol::Guild& yours,
                                                 uint32_t you);

 private:
  std::optional<protocol::GuildAction> BuildDisband(const std::string& guild);

  std::array<char, 25> name_{};
  std::array<char, 17> player_{};
  std::optional<protocol::GuildInvite> invite_;
  double invited_at_ = 0.0;
  bool disbanding_ = false;
  uint32_t war_left_ = 0;
  double war_news_at_ = 0.0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GUILD_WINDOW_H_
