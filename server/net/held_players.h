#ifndef NANOMMO_SERVER_NET_HELD_PLAYERS_H_
#define NANOMMO_SERVER_NET_HELD_PLAYERS_H_

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"

#include "common/terrain/coordinate.h"
#include "server/login/tokens.h"
#include "server/net/clients.h"
#include "server/storage/players.h"
#include "server/telemetry/metrics.h"
#include "server/world/copies.h"
#include "server/world/wars.h"
#include "server/world/world.h"

namespace nanommo {

/// Position before entering Campus Martius, saved in place of the current one.
struct Return {
  int land = 0;
  Coordinate x;
  Coordinate z;
};

/// What is saved of a player. `back` replaces a place in Campus Martius.
Progress ProgressOf(const Player& player, const Return* back);

/// The players whose lease this instance holds. Saves what changed, renews the
/// leases and passes them to another instance.
class HeldPlayers {
 public:
  /// A second of ticks, which is how often Redis writes the log to the disk.
  static constexpr uint32_t kPlaceTicks = 20;

  HeldPlayers(std::string world, PlayerCache& players, Tokens& tokens,
              Copies& copies, Clients& clients, Metrics& metrics);

  void Add(uint32_t id, const Player& loaded, std::string lease,
           const std::optional<Return>& back);

  /// Without it, the next login would have to wait for the TTL.
  void Release(uint32_t id);

  bool Holds(uint32_t id) const { return leases_.contains(id); }

  /// Keep the bag and lease here until the storage thread settles the fee.
  bool BeginFounding(uint32_t id);
  bool DeferLeave(uint32_t id, std::function<void()> leave);
  void EndFounding(uint32_t id);

  std::vector<uint32_t> Ids() const;

  /// One transaction. If a lease is lost, saves none and returns those players.
  absl::StatusOr<std::set<uint32_t>> Save(
      const std::vector<uint32_t>& ids,
      const std::optional<Traded>& traded = std::nullopt,
      const std::vector<WarKill>& kills = {});

  /// Saves what a tick changed. A change of place alone waits for the
  /// turn of the player, which comes once in kPlaceTicks.
  void SaveTick(const std::vector<WarKill>& kills);

  /// Saves all changes, as before a handover.
  void SaveAll();

  void RenewLeases();

  /// Closes the session without saving. kind is the metric label.
  void Drop(uint32_t id, const char* kind, std::string_view why);

  /// Saves the players, passes their leases on and tells the clients to
  /// reconnect. Returns the number moved.
  int Move(const std::vector<uint32_t>& ids, const std::string& host,
           uint16_t port);

 private:
  enum class Places { kNow, kInTurn };

  const Return* ReturnOf(uint32_t id) const;
  absl::StatusOr<std::set<uint32_t>> SaveIf(Places places,
                                            const std::vector<uint32_t>& ids,
                                            const std::optional<Traded>& traded,
                                            const std::vector<WarKill>& kills);
  void SaveEveryone(Places places, const std::vector<WarKill>& kills);

  std::string world_;
  PlayerCache& players_;
  Tokens& tokens_;
  Copies& copies_;
  Clients& clients_;
  Metrics& metrics_;
  std::map<uint32_t, std::string> leases_;
  std::map<uint32_t, Progress> saved_;
  std::map<uint32_t, std::function<void()>> founding_;
  std::map<uint32_t, Return> returns_;
  uint32_t tick_ = 0;
  std::chrono::steady_clock::time_point renewed_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_HELD_PLAYERS_H_
