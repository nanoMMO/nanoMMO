#ifndef NANOMMO_SERVER_WORLD_INVENTORY_H_
#define NANOMMO_SERVER_WORLD_INVENTORY_H_

#include <cstdint>
#include <optional>
#include <set>
#include <utility>

#include "absl/functional/function_ref.h"
#include "absl/status/status.h"

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/places.h"
#include "server/world/walking.h"

namespace nanommo {

/// 64 random bits that identify an unstackable item.
uint64_t NewSerial();

/// Of a rider.
Pace PaceOf(const items::Mount& mount);

/// Meters. Reach of the longest rod carried, or 0.
float RodReach(const ItemTable& table, const protocol::Inventory& carried);

/// The fastest tool of a kind that is carried, or nullptr.
const items::Item* ToolIn(const ItemTable& table,
                          const protocol::Inventory& carried,
                          std::string_view kind);

/// Bag slot of the potion that gives back `missing` health and wastes the
/// least, or else of the strongest one. Leaves out those that aren't `ready`.
/// nullopt without one.
std::optional<uint32_t> PotionFor(
    const ItemTable& table, const protocol::Inventory& carried, int missing,
    absl::FunctionRef<bool(uint32_t slot, uint32_t item)> ready);

/// Bag and worn items, as the message that is saved and sent. Items missing
/// from the table are kept, but can't be worn, used or stacked.
class Inventory {
 public:
  static constexpr uint32_t kBagSlots = nanommo::kBagSlots;

  /// The sum of two still fits in a uint32_t.
  static constexpr uint32_t kMostGold = 1'000'000'000;

  /// Bank moves that wait for the saver.
  static constexpr int kMostBankMoves = 20;

  Inventory() = default;
  explicit Inventory(protocol::Inventory items) : items_(std::move(items)) {}

  const protocol::Inventory& items() const { return items_; }
  uint32_t revision() const { return items_.revision(); }
  uint32_t gold() const { return items_.gold(); }

  const items::Stack* At(const protocol::Place& place) const;

  /// Fills stacks, then empty slots. Returns the count that didn't fit.
  uint32_t Add(const ItemTable& table, const items::Stack& stack);

  uint32_t AddGold(uint32_t amount);

  /// Returns false if it can't be worn. Used for the starting items.
  bool Wear(const ItemTable& table, const items::Stack& stack);

  /// Assigns serials to unstackable items without one.
  void Number(const ItemTable& table);

  /// Puts what's in the off hand beside a two-handed weapon in the bag, if
  /// there's room, for a character saved before the weapon took both.
  void FreeOffHand(const ItemTable& table);

  /// Moves, stacks or swaps. A count of 0 moves the whole stack. A two-handed
  /// weapon and what's in the off hand send each other to the bag, or it's
  /// refused without room there.
  absl::Status Move(const ItemTable& table, const protocol::Place& from,
                    const protocol::Place& to, uint32_t count = 0);

  absl::Status TakeOne(const protocol::Place& place);

  absl::Status Take(const protocol::Place& place, uint32_t count);

  absl::Status TakeGold(uint32_t amount);

  /// Keeps gold in the bag but unavailable to spend until the result arrives.
  absl::Status ReserveGold(uint32_t amount);
  void SettleGold(bool spent);

  /// Takes the gold and keeps the move, which the saver adds to the guild's
  /// bank as it writes this bag.
  absl::Status PutInBank(uint32_t guild, uint32_t gold);

  /// Adds the gold of a payout, once per id. False if it doesn't fit.
  bool TakePayout(uint64_t id, uint32_t gold);

  /// Forgets the bank moves that MySQL has. Doesn't change the revision.
  void Settle(const std::set<uint64_t>& moves);

  /// Changes the revision, which saves the bag again.
  void Touch() { Changed(); }

  absl::Status Destroy(const protocol::Place& place);

 private:
  items::Stack* MutableAt(const protocol::Place& place);
  void Put(const protocol::Place& place, items::Stack stack);
  void Clear(const protocol::Place& place);
  std::optional<uint32_t> EmptySlot() const;

  /// The other hand, if what it has can't be worn with an item at `place`.
  std::optional<protocol::Place> InTheWay(const ItemTable& table,
                                          const items::Item& item,
                                          const protocol::Place& place) const;

  void Changed() { items_.set_revision(items_.revision() + 1); }

  protocol::Inventory items_;
  uint32_t reserved_gold_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_INVENTORY_H_
