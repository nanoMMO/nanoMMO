#ifndef NANOMMO_SERVER_NET_SNAPSHOTS_H_
#define NANOMMO_SERVER_NET_SNAPSHOTS_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <string>

#include "asio/ip/udp.hpp"

#include "common/protocol/nanommo.pb.h"
#include "server/net/budget.h"
#include "server/net/campus_martius.h"
#include "server/net/clients.h"
#include "server/net/game_masters.h"
#include "server/net/guild_service.h"
#include "server/net/interest.h"
#include "server/net/remembered.h"
#include "server/net/serialized.h"
#include "server/net/updates.h"
#include "server/telemetry/metrics.h"
#include "server/world/copies.h"
#include "server/world/inputs.h"

namespace nanommo {

/// Sends each client the units around their player once per tick, over UDP
/// where it works and TCP elsewhere.
class Snapshots {
 public:
  /// What a snapshot shows besides the units.
  struct Sources {
    const Inputs& inputs;
    const GuildService& guilds;
    const CampusMartius& campus;
    const Updates& updates;
    GameMasters& game_masters;
  };

  Snapshots(uint32_t seed, Copies& copies, Clients& clients, Sources sources,
            asio::ip::udp::socket& udp, Metrics& metrics);

  /// changes is Hello.changes, for clients that accept delta snapshots.
  void Add(uint32_t id, bool changes);

  void Remove(uint32_t id);

  /// Takes the acks for the delta compression.
  void Heard(uint32_t id, const protocol::Input& input);

  void SetAddress(uint32_t id, const asio::ip::udp::endpoint& address);

  void Send();

 private:
  /// Returns the time spent on delta compression.
  std::chrono::nanoseconds SendCopy(uint32_t copy_id, const Copy& copy,
                                    bool full, const protocol::Battle& battle,
                                    Tally& tally);
  /// Delta snapshot for one client, up to kBudget.
  Chosen Delta(uint32_t id, uint32_t copy_id,
               std::span<const Serialized* const> units, const Player& player,
               Origin origin, int64_t sent, Tally& tally);
  void SendTo(const asio::ip::udp::endpoint& client,
              std::shared_ptr<const std::string> part, std::string own);

  uint32_t seed_;
  Copies& copies_;
  Clients& clients_;
  Sources sources_;
  asio::ip::udp::socket& udp_;
  Metrics& metrics_;
  int ticks_ = 0;
  Views views_;
  Cells field_cells_;
  std::map<uint32_t, asio::ip::udp::endpoint> addresses_;
  /// Ack state per client for delta compression.
  std::map<uint32_t, Remembered> remembered_;
  std::set<uint32_t> take_changes_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_SNAPSHOTS_H_
