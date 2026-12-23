#ifndef NANOMMO_CLIENT_NET_INBOX_H_
#define NANOMMO_CLIENT_NET_INBOX_H_

#include <cstdint>
#include <deque>
#include <optional>
#include <string_view>
#include <vector>

#include "absl/status/status.h"

#include "common/protocol/drops.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"

namespace nanommo {

/// Parses the messages of a world server and keeps the latest of each kind.
class Inbox {
 public:
  absl::Status Take(std::string_view message);

  void Add(const protocol::World& part);

  /// Prepends the chat of the previous instance after a Move.
  void KeepChat(const std::deque<protocol::Chat>& earlier);

  const protocol::World& world() const { return world_; }
  /// Oldest first.
  const std::deque<protocol::Chat>& chat() const { return chat_; }
  void TellSeen(protocol::Input& input) const { parts_.TellSeen(input); }
  const std::optional<protocol::Move>& move() const { return move_; }
  const protocol::Inventory& inventory() const { return inventory_; }
  const protocol::Quests& quests() const { return quests_; }
  const protocol::Guild& guild() const { return guild_; }
  const protocol::Trade& trade() const { return trade_; }
  const protocol::Duel& duel() const { return duel_; }
  const protocol::Party& party() const { return party_; }
  const SeenDrops& drops() const { return drops_; }
  std::vector<SeenDrops::Taken> TakeTaken() { return drops_.TakeTaken(); }

  /// Oldest first. Clears the queue.
  std::vector<protocol::Event> TakeEvents();
  /// Pending guild invitation. Clears it.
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
  SeenDrops drops_;
  std::optional<protocol::GuildInvite> invite_;
  std::vector<protocol::Event> events_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_INBOX_H_
