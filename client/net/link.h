#ifndef NANOMMO_CLIENT_NET_LINK_H_
#define NANOMMO_CLIENT_NET_LINK_H_

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// What has come from the server and gone to it since the link was made.
struct Traffic {
  uint64_t bytes_in = 0;
  uint64_t bytes_out = 0;
  uint64_t messages_in = 0;
  uint64_t messages_out = 0;
  /// The worlds come as datagrams, which a lost one doesn't hold up.
  bool udp = false;
};

/// Where the client's world comes from, and where what the player does goes.
class Link {
 public:
  virtual ~Link() = default;

  /// Takes in what's arrived, without waiting.
  virtual void Poll() = 0;

  virtual void Send(const protocol::Input& input) = 0;

  virtual bool connected() const = 0;

  /// All zero for a world that runs in the client.
  virtual Traffic traffic() const { return {}; }

  virtual const protocol::World& world() const = 0;

  /// The oldest first.
  virtual const std::deque<protocol::Chat>& chat() const = 0;

  /// The lines said on the instance we're moving from.
  virtual void KeepChat(const std::deque<protocol::Chat>& earlier) = 0;

  /// For the server to leave out of the next worlds what these had.
  virtual void TellSeen(protocol::Input& input) const = 0;

  /// Where to go, once the instance hands its players over.
  virtual const std::optional<protocol::Move>& move() const = 0;

  virtual const protocol::Inventory& inventory() const = 0;
  virtual const protocol::Quests& quests() const = 0;
  /// Without a name for none.
  virtual const protocol::Guild& guild() const = 0;
  /// These have nobody in them for none.
  virtual const protocol::Trade& trade() const = 0;
  virtual const protocol::Duel& duel() const = 0;
  virtual const protocol::Party& party() const = 0;

  /// The oldest first, handed over once.
  virtual std::vector<protocol::Event> TakeEvents() = 0;

  /// The guild that asked us to join, handed over once.
  virtual std::optional<protocol::GuildInvite> TakeInvite() = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_LINK_H_
