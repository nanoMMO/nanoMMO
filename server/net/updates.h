#ifndef NANOMMO_SERVER_NET_UPDATES_H_
#define NANOMMO_SERVER_NET_UPDATES_H_

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "server/net/clients.h"
#include "server/net/drop_news.h"
#include "server/telemetry/events.h"
#include "server/world/copies.h"

namespace nanommo {

/// Messages sent over TCP once per change, in contrast to the snapshots.
class Updates {
 public:
  Updates(Copies& copies, Clients& clients)
      : copies_(copies), clients_(clients) {}

  /// drops is Hello.drops. Other clients get World.ground.
  void Add(uint32_t id, bool drops);

  void Remove(uint32_t id);

  bool TakesDrops(uint32_t id) const { return take_drops_.contains(id); }

  void SendEvents(const std::vector<Event>& happened);
  void SendDrops();
  void SendBags();
  void SendQuests();
  void SendTrades();
  void SendDuels();

 private:
  Copies& copies_;
  Clients& clients_;
  std::set<uint32_t> take_drops_;
  std::map<uint32_t, std::optional<DropsTold>> told_drops_;
  /// Last revision sent by player id.
  std::map<uint32_t, uint32_t> sent_bags_;
  std::map<uint32_t, uint32_t> sent_quests_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_UPDATES_H_
