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
  /// For servers from before bags, and possibly the website.
  uint32_t weapon = 0;
  std::set<uint32_t> skills;
  /// Names by skill id.
  std::map<uint32_t, std::string> designs;
  /// Incremented by each change to the bag.
  uint32_t items_revision = 0;
  std::map<uint32_t, uint32_t> quests;
  std::set<uint32_t> quests_done;
  std::set<std::string> flags;
  std::map<uint32_t, uint32_t> professions;
  /// Nonzero once the quests have changed, even if none is left.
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

/// The leases and the saves of the characters that play, in Redis alone. The
/// tick uses it, and has no connection to MySQL.
///
/// A lease has the form "<instance> <fencing token>" and expires after kLease
/// unless renewed. An instance that lost it can't overwrite newer progress,
/// since Save() compares the whole value.
class PlayerCache {
 public:
  static constexpr std::chrono::milliseconds kLease{10000};

  explicit PlayerCache(Redis& redis) : redis_(redis) {}

  /// Takes or renews the lease. FailedPrecondition if another has it.
  absl::StatusOr<std::string> Lease(const std::string& world, uint32_t id,
                                    const std::string& instance);

  /// Returns the players whose lease was lost.
  absl::StatusOr<std::set<uint32_t>> Renew(
      const std::string& world, const std::map<uint32_t, std::string>& leases);

  /// Whether an instance has the character. False if Redis doesn't answer.
  bool Playing(const std::string& world, uint32_t id);
  /// Those of the characters that an instance has, in one round trip.
  std::set<uint32_t> Playing(const std::string& world,
                             const std::vector<uint32_t>& ids);

  /// No effect on a lease that another instance holds.
  absl::Status Release(const std::string& world, uint32_t id,
                       const std::string& lease);

  /// Hands the leases to `next`. Returns the players transferred.
  absl::StatusOr<std::set<uint32_t>> Pass(
      const std::string& world, const std::map<uint32_t, std::string>& leases,
      const std::string& next);

  /// One transaction, for the two bags of a trade. If a lease is lost, saves
  /// none and returns those players.
  absl::StatusOr<std::set<uint32_t>> Save(
      const std::string& world, const std::map<uint32_t, Progress>& changed,
      const std::map<uint32_t, protocol::Inventory>& bags = {},
      const std::map<uint32_t, std::string>& leases = {},
      const std::optional<Traded>& traded = std::nullopt,
      const std::vector<WarKill>& kills = {});

 private:
  Redis& redis_;
};

struct CharacterName {
  uint32_t id = 0;
  /// As stored.
  std::string name;
};

/// Write-behind persistence of the characters, with Redis in front of MySQL.
///
/// ```
///  world, each tick               Redis                     saver, every 5 s
///  PlayerCache::Save()                                                Flush()
///   |                                                                    |
///   |--HSET------------> player:<world>:<id> --HMGET-------------------->|
///   |--SADD------------> players:unsaved --SPOP, SADD--> players:saving  |
///   |--XADD------------> trades, war_kills --XREAD---------------------->|
///   |                                                                    |
///   +--one EVAL, applied if each lease       one MySQL transaction per --+
///      playing:<world>:<id> is still held    batch, then DEL players:saving
/// ```
///
/// A failed flush moves players:saving back into players:unsaved.
class Players {
 public:
  static constexpr int kBatch = 500;
  static constexpr std::size_t kItemRows = 1000;

  Players(Database& database, Redis& redis)
      : database_(database), redis_(redis) {}

  /// MySQL with the newer values from Redis on top. NotFound if missing.
  absl::StatusOr<Player> Load(const std::string& world, uint32_t id);

  /// Writes unsaved players to MySQL and returns their number. One saver at a
  /// time.
  absl::StatusOr<int> Flush();

  absl::StatusOr<int> Unsaved();

  /// Number of serials found on more than one item.
  absl::StatusOr<int> Duplicates();

  /// NotFound if missing. The lookup ignores case.
  absl::StatusOr<CharacterName> Named(const std::string& world,
                                      const std::string& name);

  absl::Status Ban(const std::string& world, const std::string& name,
                   bool banned);

  absl::Status Report(const std::string& world, uint32_t reporter,
                      const std::string& name, const std::string& reason);

 private:
  /// From MySQL, as the field `skills` has them in Redis.
  absl::StatusOr<std::string> SkillsOf(uint32_t id);
  absl::Status PutBack();

  Database& database_;
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_PLAYERS_H_
