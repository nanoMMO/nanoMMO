#ifndef NANOMMO_CLIENT_NET_INBOX_H_
#define NANOMMO_CLIENT_NET_INBOX_H_

#include <cstdint>
#include <deque>
#include <optional>
#include <string_view>
#include <vector>

#include "absl/status/status.h"

#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"

namespace nanommo {

/// A world server's messages, filed by kind for the game to read each frame.
class Inbox {
 public:
  absl::Status Take(std::string_view message);

  void Add(const protocol::World& part);

  /// The lines said on the instance we're moving from.
  void KeepChat(const std::deque<protocol::Chat>& earlier);

  const protocol::World& world() const { return world_; }
  /// The oldest first.
  const std::deque<protocol::Chat>& chat() const { return chat_; }
  void TellSeen(protocol::Input& input) const { parts_.TellSeen(input); }
  const std::optional<protocol::Move>& move() const { return move_; }
  const protocol::Inventory& inventory() const { return inventory_; }
  const protocol::Quests& quests() const { return quests_; }
  const protocol::Guild& guild() const { return guild_; }
  const protocol::Trade& trade() const { return trade_; }
  const protocol::Duel& duel() const { return duel_; }
  const protocol::Party& party() const { return party_; }

  /// The oldest first, handed over once.
  std::vector<protocol::Event> TakeEvents();
  /// The guild that asked us to join, handed over once.
  std::optional<protocol::GuildInvite> TakeInvite();

 private:
  Parts parts_;
  protocol::World world_;
  std::deque<protocol::Chat> chat_;
  std::optional<protocol::Move> move_;
  protocol::Inventory inventory_;
  protocol::Quests quests_;
  protocol::Guild guild_;
  protocol::Trade trade_;
  protocol::Duel duel_;
  protocol::Party party_;
  std::optional<protocol::GuildInvite> invite_;
  std::vector<protocol::Event> events_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_INBOX_H_
