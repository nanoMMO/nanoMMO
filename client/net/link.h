#ifndef NANOMMO_CLIENT_NET_LINK_H_
#define NANOMMO_CLIENT_NET_LINK_H_

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "common/protocol/drops.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Totals since the link was opened.
struct Traffic {
  uint64_t bytes_in = 0;
  uint64_t bytes_out = 0;
  uint64_t messages_in = 0;
  uint64_t messages_out = 0;
  /// Whether snapshots arrive over UDP.
  bool udp = false;
};

/// Connection to a world server, or to a world in the same process.
class Link {
 public:
  virtual ~Link() = default;

  /// Reads what has arrived, without blocking.
  virtual void Poll() = 0;

  virtual void Send(const protocol::Input& input) = 0;

  virtual bool connected() const = 0;

  /// Zero for the in-process world.
  virtual Traffic traffic() const { return {}; }

  virtual const protocol::World& world() const = 0;

  /// Oldest first.
  virtual const std::deque<protocol::Chat>& chat() const = 0;

  /// Prepends the chat of the previous instance after a Move.
  virtual void KeepChat(const std::deque<protocol::Chat>& earlier) = 0;

  /// Acks snapshots in Input.seen and seen_before, for delta compression.
  virtual void TellSeen(protocol::Input& input) const = 0;

  /// Set when the instance hands the player over to another one.
  virtual const std::optional<protocol::Move>& move() const = 0;

  virtual const protocol::Inventory& inventory() const = 0;
  virtual const protocol::Quests& quests() const = 0;
  /// Empty name if none.
  virtual const protocol::Guild& guild() const = 0;
  /// The other party is empty if none.
  virtual const protocol::Trade& trade() const = 0;
  virtual const protocol::Duel& duel() const = 0;
  virtual const protocol::Party& party() const = 0;

  virtual const SeenDrops& drops() const = 0;

  /// Oldest first. Clears the queue.
  virtual std::vector<SeenDrops::Taken> TakeTaken() = 0;

  /// Oldest first. Clears the queue.
  virtual std::vector<protocol::Event> TakeEvents() = 0;

  /// Pending guild invitation. Clears it.
  virtual std::optional<protocol::GuildInvite> TakeInvite() = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_LINK_H_
