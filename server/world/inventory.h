#ifndef NANOMMO_SERVER_WORLD_INVENTORY_H_
#define NANOMMO_SERVER_WORLD_INVENTORY_H_

#include <cstdint>
#include <utility>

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

/// Bag and worn items, as the message that is saved and sent. Items missing
/// from the table are kept, but can't be worn, used or stacked.
class Inventory {
 public:
  static constexpr uint32_t kBagSlots = nanommo::kBagSlots;

  /// The sum of two still fits in a uint32_t.
  static constexpr uint32_t kMostGold = 1'000'000'000;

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

  /// Moves, stacks or swaps. A count of 0 moves the whole stack.
  absl::Status Move(const ItemTable& table, const protocol::Place& from,
                    const protocol::Place& to, uint32_t count = 0);

  absl::Status TakeOne(const protocol::Place& place);

  absl::Status Take(const protocol::Place& place, uint32_t count);

  absl::Status TakeGold(uint32_t amount);

  absl::Status Destroy(const protocol::Place& place);

 private:
  items::Stack* MutableAt(const protocol::Place& place);
  void Put(const protocol::Place& place, items::Stack stack);
  void Clear(const protocol::Place& place);
  void Changed() { items_.set_revision(items_.revision() + 1); }

  protocol::Inventory items_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_INVENTORY_H_
