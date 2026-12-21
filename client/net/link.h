#ifndef NANOMMO_CLIENT_NET_LINK_H_
#define NANOMMO_CLIENT_NET_LINK_H_

#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Where the client's world comes from, and where what the player does goes.
class Link {
 public:
  virtual ~Link() = default;

  /// Takes in what's arrived, without waiting.
  virtual void Poll() = 0;

  virtual void Send(const protocol::Input& input) = 0;

  virtual bool connected() const = 0;

  virtual const protocol::World& world() const = 0;

  /// The oldest first.
  virtual const std::deque<protocol::Chat>& chat() const = 0;

  /// The lines said on the instance we're moving from.
  virtual void KeepChat(const std::deque<protocol::Chat>& earlier) = 0;

  /// When the newest world was sent, for the server to send what changed since.
  virtual int64_t whole() const = 0;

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
