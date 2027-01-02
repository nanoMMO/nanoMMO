#ifndef NANOMMO_CLIENT_UI_GUILD_WINDOW_H_
#define NANOMMO_CLIENT_UI_GUILD_WINDOW_H_

#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "client/ui/game_menu.h"
#include "client/ui/players_near.h"
#include "common/content/guilds.pb.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

const char* RankName(protocol::Rank rank);

/// "29:05", minutes and seconds.
std::string TimeLeft(uint32_t seconds);

/// "Victory", "Defeat" or "Draw" for a war that is over.
const char* ResultOf(const protocol::GuildWar& war);

/// The open ask for a war that `yours` can accept, which the leader has a
/// minute for. now is in seconds since the epoch.
const protocol::Chat* WarAsk(const std::deque<protocol::Chat>& chat,
                             const protocol::Guild& yours, int64_t now);

/// An amount of gold as typed, from 1 to 999,999,999.
std::optional<uint32_t> TypedGold(std::string_view text);

/// Counts a war down between the server's messages.
class WarClock {
 public:
  /// Seconds left at now, in seconds of the client's clock.
  uint32_t Left(const protocol::GuildWar& war, double now);

 private:
  uint32_t told_ = 0;
  double told_at_ = 0.0;
};

class GuildWindow {
 public:
  explicit GuildWindow(const guilds::Guilds& guilds) : rules_(guilds) {}

  void Invited(protocol::GuildInvite invite);

  /// Seconds.
  uint32_t WarLeft(const protocol::GuildWar& war);

  std::optional<protocol::GuildAction> BuildQuestion();

  std::optional<protocol::GuildAction> BuildWarQuestion(
      const std::deque<protocol::Chat>& chat, const protocol::Guild& yours);

  std::optional<protocol::GuildAction> BuildPage(
      const MenuPage& page, const protocol::Guild& yours, uint32_t you,
      const std::vector<PlayerNear>& near, uint32_t gold);

 private:
  std::optional<protocol::GuildAction> BuildDisband(
      const protocol::Guild& yours);
  void BuildSwitch(const MenuPage& page);
  std::optional<protocol::GuildAction> BuildRoster(
      const MenuPage& page, const protocol::Guild& yours, uint32_t you,
      const std::vector<PlayerNear>& near);
  std::optional<protocol::GuildAction> BuildBank(const MenuPage& page,
                                                 const protocol::Guild& yours);

  const guilds::Guilds& rules_;
  std::array<char, 25> name_{};
  std::array<char, 17> player_{};
  PlayersNearList near_;
  std::array<char, 10> gold_{};
  std::optional<protocol::GuildInvite> invite_;
  double invited_at_ = 0.0;
  bool disbanding_ = false;
  // In place of the members.
  bool shows_bank_ = false;
  // Time of the last ask answered.
  int64_t war_answered_ = 0;
  WarClock war_clock_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GUILD_WINDOW_H_
