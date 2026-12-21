#ifndef NANOMMO_SERVER_WORLD_INVENTORY_H_
#define NANOMMO_SERVER_WORLD_INVENTORY_H_

#include <cstdint>
#include <utility>

#include "absl/status/status.h"

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/places.h"

namespace nanommo {

/// 64 random bits, for an item that doesn't stack.
uint64_t NewSerial();

/// In meters, for the longest rod in the bag or worn, or 0 for none.
float RodReach(const ItemTable& table, const protocol::Inventory& carried);

/// The bag and what's worn, as the message that's saved and sent.
/// Items the table lacks stay put, but can't be worn, used or stacked.
class Inventory {
 public:
  static constexpr uint32_t kBagSlots = nanommo::kBagSlots;

  /// A billion, as two of these still fit in a uint32_t.
  static constexpr uint32_t kMostGold = 1'000'000'000;

  Inventory() = default;
  explicit Inventory(protocol::Inventory items) : items_(std::move(items)) {}

  const protocol::Inventory& items() const { return items_; }
  uint32_t revision() const { return items_.revision(); }
  uint32_t gold() const { return items_.gold(); }

  const items::Stack* At(const protocol::Place& place) const;

  /// Fills stacks and then empty slots. Returns how many didn't fit.
  uint32_t Add(const ItemTable& table, const items::Stack& stack);

  uint32_t AddGold(uint32_t amount);

  /// Returns whether it did, for a new player's kit.
  bool Wear(const ItemTable& table, const items::Stack& stack);

  /// Gives serials to items without one, such as the kit's.
  void Number(const ItemTable& table);

  /// A count of 0 moves all. Moves, stacks or swaps, or says why it can't.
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
