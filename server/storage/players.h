#ifndef NANOMMO_SERVER_STORAGE_PLAYERS_H_
#define NANOMMO_SERVER_STORAGE_PLAYERS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "server/storage/database.h"
#include "server/storage/redis.h"
#include "server/world/world.h"

namespace nanommo {

struct Progress {
  Coordinate x;
  Coordinate z;
  uint32_t experience = 0;
  int health = 0;
  int land = 0;
  /// Read by servers from before bags, and perhaps by the website.
  uint32_t weapon = 0;
  std::set<uint32_t> skills;
  /// With the names they gave them.
  std::map<uint32_t, std::string> designs;
  /// Goes up with each change to the bag, to tell when it needs saving.
  uint32_t items_revision = 0;
  std::map<uint32_t, uint32_t> quests;
  std::set<uint32_t> quests_done;
  std::set<std::string> flags;
  std::map<uint32_t, uint32_t> professions;
  /// Not 0 once the quests have changed, even when all were given up.
  uint32_t quests_revision = 0;
  uint32_t faction = 0;

  bool operator==(const Progress&) const = default;
};

struct Traded {
  std::string id;
  uint32_t player = 0;
  protocol::TradeSide player_gave;
  uint32_t partner = 0;
  protocol::TradeSide partner_gave;
};

class Players {
 public:
  static constexpr int kBatch = 500;
  static constexpr std::size_t kItemRows = 1000;
  static constexpr std::chrono::milliseconds kLease{10000};

  Players(Database& database, Redis& redis)
      : database_(database), redis_(redis) {}

  /// From MySQL, with what Redis has on top. NotFound for no such character.
  absl::StatusOr<Player> Load(const std::string& world, uint32_t id);

  /// The lease has the instance and a fencing number above the ones before.
  /// FailedPrecondition if another instance has it.
  absl::StatusOr<std::string> Lease(const std::string& world, uint32_t id,
                                    const std::string& instance);

  /// Returns the players whose leases have changed.
  absl::StatusOr<std::set<uint32_t>> Renew(
      const std::string& world, const std::map<uint32_t, std::string>& leases);

  /// Leaves a lease that another instance has taken since.
  absl::Status Release(const std::string& world, uint32_t id,
                       const std::string& lease);

  /// Returns the players whose leases it handed over.
  absl::StatusOr<std::set<uint32_t>> Pass(
      const std::string& world, const std::map<uint32_t, std::string>& leases,
      const std::string& next);

  /// One transaction, which keeps the two bags of a trade together.
  /// If a lease has changed, saves none and returns those players.
  absl::StatusOr<std::set<uint32_t>> Save(
      const std::string& world, const std::map<uint32_t, Progress>& changed,
      const std::map<uint32_t, protocol::Inventory>& bags = {},
      const std::map<uint32_t, std::string>& leases = {},
      const std::optional<Traded>& traded = std::nullopt,
      const std::vector<WarKill>& kills = {});

  /// Moves unsaved players from Redis to MySQL, and returns how many.
  /// One saver runs at a time.
  absl::StatusOr<int> Flush();

  absl::StatusOr<int> Unsaved();

  /// Serials that more than one item has, as a duplicated item would.
  absl::StatusOr<int> Duplicates();

  /// The name as they gave it, looked up in whatever case.
  absl::StatusOr<std::string> NameOf(const std::string& world,
                                     const std::string& name);

  absl::Status Ban(const std::string& world, const std::string& name,
                   bool banned);

  absl::Status Report(const std::string& world, uint32_t reporter,
                      const std::string& name, const std::string& reason);

 private:
  absl::Status PutBack();

  Database& database_;
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_PLAYERS_H_
