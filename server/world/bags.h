#ifndef NANOMMO_SERVER_WORLD_BAGS_H_
#define NANOMMO_SERVER_WORLD_BAGS_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

#include "absl/status/status.h"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/world/drops.h"
#include "server/world/scene.h"
#include "server/world/trading.h"

namespace nanommo {

/// What players do with the items in their bags and on the ground. An item
/// offered in a trade stays where it is.
class Bags {
 public:
  /// Lifetime of an item thrown from a bag. A monster's drops have kLootTime.
  static constexpr std::chrono::minutes kGroundTime{5};
  /// Meters.
  static constexpr float kGroundSight = 64.0f;

  Bags(Scene& scene, const Trading& trading)
      : scene_(scene), trading_(trading) {}

  absl::Status Move(uint32_t id, const protocol::Place& from,
                    const protocol::Place& to, uint32_t count = 0);

  absl::Status Destroy(uint32_t id, const protocol::Place& place);

  /// Throws it on the ground.
  absl::Status Drop(uint32_t id, const protocol::Place& place);

  /// Fails if a part of it doesn't fit in the bag, which stays on the ground.
  absl::Status PickUp(uint32_t id, uint32_t drop);
  /// Takes all within kGatherReach that the player may take.
  absl::Status PickUpAll(uint32_t id);

  absl::Status Use(uint32_t id, uint32_t slot);
  /// Uses the healing potion that suits the missing health, out of those that
  /// have cooled down.
  absl::Status Drink(uint32_t id);

  absl::Status ReserveGuildFee(uint32_t id);
  void SettleGuildFee(uint32_t id, bool founded);

  absl::Status Deliver(uint32_t id, uint32_t item, uint32_t count,
                       uint32_t price);

  /// Takes the gold out of the bag, for the bank of the guild.
  absl::Status PutInBank(uint32_t id, uint32_t guild, uint32_t gold);

  /// Gold out of a guild's bank. Ok without an effect if the bag has had the
  /// payout, ResourceExhausted if the gold doesn't fit.
  absl::Status PayOut(uint32_t id, uint64_t payout, uint32_t gold);

  /// Forgets the bank moves that MySQL has.
  void Settle(uint32_t id, const std::set<uint64_t>& moves);

  /// Saves the bag again if it has bank moves, which a saver that knows none
  /// may have left.
  void ResaveBankMoves(uint32_t id);

  /// Drops the player's rolls on the ground.
  void Loot(uint32_t id, const Player& player, uint32_t monster_id,
            const Monster& monster);

  /// Removes what has lain too long.
  void Step() { drops_.Step(scene_.clock()); }

  std::vector<protocol::GroundItem> Near(uint32_t id) const;
  /// Without the serial, which is the server's.
  protocol::GroundItem Shown(uint32_t drop, const Dropped& dropped) const;

  const Drops& drops() const { return drops_; }
  Drops& drops() { return drops_; }

 private:
  absl::Status MayTake(uint32_t id, const Dropped& dropped) const;
  /// Returns what doesn't fit in the bag.
  std::optional<Part> Take(uint32_t id, Player& player, uint32_t drop);
  /// A free place near `around`, reached on foot.
  Position PlaceNear(Position around);

  Scene& scene_;
  const Trading& trading_;
  Drops drops_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_BAGS_H_
