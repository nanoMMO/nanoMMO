#ifndef NANOMMO_SERVER_NET_SNAPSHOTS_H_
#define NANOMMO_SERVER_NET_SNAPSHOTS_H_

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "asio/ip/udp.hpp"

#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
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
#include "server/world/field.h"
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
    /// The server has a storyteller.
    bool stories = false;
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
  struct Shared;
  struct Viewer;

  /// In the order of a tick.
  ///
  /// ```
  ///   Share()          the units, NPCs and blights of a copy, serialized once
  ///     |
  ///   Views::Fill()    who sees what, by cells
  ///     |
  ///   SendView()       for each client
  ///     +-- Delta()    units that changed for them, up to kBudget
  ///     +-- OwnPart()  their own fields, the sky, the battle, the dungeon
  ///     +-- SendDatagrams() over UDP, or SendFramed() over TCP
  /// ```
  void SendCopy(uint32_t copy_id, const Copy& copy, bool full,
                const protocol::Battle& battle, Tally& tally);
  Shared Share(uint32_t copy_id, const Copy& copy, bool full,
               const protocol::Battle& battle);
  /// Bosses and towers, which are sent as monsters and share their id space.
  void ShareField(const Field& field, Units& units);
  void SendView(const Viewer& viewer, const View& view,
                std::span<const Serialized* const> units, Shared& shared,
                Tally& tally);
  Chosen Delta(const Viewer& viewer, std::span<const Serialized* const> units,
               const Shared& shared, Tally& tally);
  protocol::World OwnPart(const Viewer& viewer, bool changes, Shared& shared);
  /// Both return the bytes sent. `own` is repeated in each datagram.
  std::size_t SendDatagrams(const asio::ip::udp::endpoint& client,
                            const std::vector<Piece>& pieces, Origin origin,
                            int64_t sent, const std::string& own);
  std::size_t SendFramed(uint32_t id, const std::vector<Piece>& pieces,
                         Origin origin, int64_t sent, std::string own);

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
