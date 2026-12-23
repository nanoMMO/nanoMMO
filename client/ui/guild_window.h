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

/// "29:05", minutes and seconds.
std::string TimeLeft(uint32_t seconds);

/// Guild roster and actions, or the form to found a guild.
class GuildWindow {
 public:
  void Invited(protocol::GuildInvite invite);

  /// Guild invitation. Returns the player's answer.
  std::optional<protocol::GuildAction> BuildQuestion();

  /// Part of the Party and guild tab. Returns the requested action.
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
