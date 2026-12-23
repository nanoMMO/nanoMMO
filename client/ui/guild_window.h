#ifndef NANOMMO_CLIENT_UI_GUILD_WINDOW_H_
#define NANOMMO_CLIENT_UI_GUILD_WINDOW_H_

#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>

#include "client/ui/game_menu.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

const char* RankName(protocol::Rank rank);

/// "29:05", minutes and seconds.
std::string TimeLeft(uint32_t seconds);

/// The open ask for a war that `yours` can accept, which its leader has a
/// minute for. now is in seconds since the epoch.
const protocol::Chat* WarAsk(const std::deque<protocol::Chat>& chat,
                             const protocol::Guild& yours, int64_t now);

class GuildWindow {
 public:
  void Invited(protocol::GuildInvite invite);

  std::optional<protocol::GuildAction> BuildQuestion();

  std::optional<protocol::GuildAction> BuildWarQuestion(
      const std::deque<protocol::Chat>& chat, const protocol::Guild& yours);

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
  // Time of the last ask answered.
  int64_t war_answered_ = 0;
  uint32_t war_left_ = 0;
  double war_news_at_ = 0.0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GUILD_WINDOW_H_
