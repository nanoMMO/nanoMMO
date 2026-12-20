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

/// What we keep of a player from one session to the next.
struct Progress {
  Coordinate x;
  Coordinate z;
  uint32_t experience = 0;
  int health = 0;
  int land = 0;
  /// What's in their main hand, which servers from before bags read, and the
  /// website might.
  uint32_t weapon = 0;
  std::set<uint32_t> skills;
  /// The skills they've designed, with the names they gave them, which are
  /// saved with the skills.
  std::map<uint32_t, std::string> designs;
  /// Their bag's revision, which goes up with each change to it, so that
  /// telling whether it needs saving takes a number, not the bag.
  uint32_t items_revision = 0;
  /// The quests they're on, with how many they've killed for each, and the
  /// ones they've done, by their ids.
  std::map<uint32_t, uint32_t> quests;
  std::set<uint32_t> quests_done;
  /// The flags set on them, by name, which are saved with their quests.
  std::set<std::string> flags;
  /// Their experience per crafting profession, by its number, which is saved
  /// with their quests too.
  std::map<uint32_t, uint32_t> professions;
  /// Their quests' revision, which goes up with each change to them. Saved
  /// with them, it tells a player who's given up all they were on from a hash
  /// from before there were quests, which leaves MySQL's.
  uint32_t quests_revision = 0;
  /// The faction they've sworn to, by its id, or 0 for none. They swear to it
  /// in the world, which saves it with the rest of them, as it does what they
  /// learn, through Redis.
  uint32_t faction = 0;

  bool operator==(const Progress&) const = default;
};

/// A trade that's done, for the record: an id of its own, and each side, with
/// what they gave, serials and all.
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
  /// The most rows of the bags that go in one statement.
  static constexpr std::size_t kItemRows = 1000;
  /// How long a lease on a player lasts, unless its instance renews it.
  static constexpr std::chrono::milliseconds kLease{10000};

  Players(Database& database, Redis& redis)
      : database_(database), redis_(redis) {}

  /// The character, by its id, in the world, from MySQL, with what Redis has
  /// on top, as that's newer. A NotFound error says there's no such character
  /// in this world.
  absl::StatusOr<Player> Load(const std::string& world, uint32_t id);

  /// Leases the character to the instance until released or expired, returning
  /// the lease with the instance id and a fencing number above all before. A
  /// handed-over lease is its own, another's FailedPrecondition.
  absl::StatusOr<std::string> Lease(const std::string& world, uint32_t id,
                                    const std::string& instance);

  /// Keeps the leases, by player, for another kLease, all in one round trip:
  /// those that are still as given. Returns the players whose leases aren't.
  absl::StatusOr<std::set<uint32_t>> Renew(
      const std::string& world, const std::map<uint32_t, std::string>& leases);

  /// Ends the player's lease, if it's still as given, so that they can play
  /// on another instance at once. One that another instance has since stays.
  absl::Status Release(const std::string& world, uint32_t id,
                       const std::string& lease);

  /// Hands each of the leases, by player, that's still as given, to the next
  /// instance, with a new fencing number, all in one round trip. Returns the
  /// players whose leases it handed over.
  absl::StatusOr<std::set<uint32_t>> Pass(
      const std::string& world, const std::map<uint32_t, std::string>& leases,
      const std::string& next);

  /// Into Redis in one round trip and transaction, marked unsaved, changed bags
  /// apart, which keeps a trade's two bags together. Unless all leases are as
  /// given it saves none and returns the others, which stops a stale instance
  /// overwriting. Trade records and war kills go to their streams.
  absl::StatusOr<std::set<uint32_t>> Save(
      const std::string& world, const std::map<uint32_t, Progress>& changed,
      const std::map<uint32_t, protocol::Inventory>& bags = {},
      const std::map<uint32_t, std::string>& leases = {},
      const std::optional<Traded>& traded = std::nullopt,
      const std::vector<WarKill>& kills = {});

  /// Moves unsaved players of all worlds from Redis to MySQL in batches, each a
  /// transaction with its bags, trades first and war kills as rows, and returns
  /// how many. One saver runs at a time, and a batch stays in a Redis set until
  /// MySQL has it, which hands a dead saver's batch to the next flush.
  absl::StatusOr<int> Flush();

  /// How many players are marked unsaved in Redis, waiting for a flush, or in
  /// a batch that isn't in MySQL yet, or both, each once.
  absl::StatusOr<int> Unsaved();

  /// The serials that more than one item in MySQL has, as only a copy of an
  /// item can have another's.
  absl::StatusOr<int> Duplicates();

  /// The name of the world's character called that, whatever its case, as
  /// they gave it, or NotFound when nobody's called that.
  absl::StatusOr<std::string> NameOf(const std::string& world,
                                     const std::string& name);

  /// Keeps the account of the world's character of that name from logging in,
  /// or lets it in again. A NotFound error says there's no such character.
  absl::Status Ban(const std::string& world, const std::string& name,
                   bool banned);

  /// Keeps the player's report on the world's character of that name, for the
  /// website. A NotFound error says there's no such character.
  absl::Status Report(const std::string& world, uint32_t reporter,
                      const std::string& name, const std::string& reason);

 private:
  /// Puts a batch that wasn't saved back into the sets of those unsaved.
  absl::Status PutBack();

  Database& database_;
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_PLAYERS_H_
