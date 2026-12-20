#ifndef NANOMMO_SERVER_WORLD_INVENTORY_H_
#define NANOMMO_SERVER_WORLD_INVENTORY_H_

#include <cstdint>
#include <utility>

#include "absl/status/status.h"

#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/places.h"

namespace nanommo {

/// A serial for one of an item that doesn't stack: 64 random bits from the
/// system, so that two items share one by chance about once in 2^64 for each
/// pair, which is never.
uint64_t NewSerial();

/// How far the longest fishing rod in the bag or worn casts, in metres, or 0
/// for none.
float RodReach(const ItemTable& table, const protocol::Inventory& carried);

/// What a player carries in a bag of kBagSlots and wears, an item a slot, as
/// the saved and sent message, revised per change. Items the table lacks stay
/// put, losing none to a content mistake, but can't be worn, used or stacked.
class Inventory {
 public:
  static constexpr uint32_t kBagSlots = nanommo::kBagSlots;

  /// The most gold a player carries: a billion, so that adding any two
  /// amounts of it never goes past what a uint32_t holds.
  static constexpr uint32_t kMostGold = 1'000'000'000;

  Inventory() = default;
  explicit Inventory(protocol::Inventory items) : items_(std::move(items)) {}

  const protocol::Inventory& items() const { return items_; }
  uint32_t revision() const { return items_.revision(); }
  uint32_t gold() const { return items_.gold(); }

  /// What's at the place, or nullptr when it's empty, or isn't a place.
  const items::Stack* At(const protocol::Place& place) const;

  /// Into the bag: onto stacks of the item that have room, then into empty
  /// slots, from the first. Returns how many didn't fit.
  uint32_t Add(const ItemTable& table, const items::Stack& stack);

  /// Adds the gold, up to kMostGold, and returns how much didn't fit.
  uint32_t AddGold(uint32_t amount);

  /// Wears it, if it's worn and its slot is free, and returns whether it did,
  /// as for a new player's kit.
  bool Wear(const ItemTable& table, const items::Stack& stack);

  /// Gives each item that doesn't stack and has no serial, such as the kit's
  /// or one saved before serials, a NewSerial, and moves to the next revision
  /// if it gave any, so that they're saved.
  void Number(const ItemTable& table);

  /// Moves count of what's at from to to, or all of it for zero, into an empty
  /// place, onto a stack of the same item as room allows, or swapping. Worn
  /// items go in their slot, and an error says why not in words for the player.
  absl::Status Move(const ItemTable& table, const protocol::Place& from,
                    const protocol::Place& to, uint32_t count = 0);

  /// Takes one off the stack at the place, as using one does.
  absl::Status TakeOne(const protocol::Place& place);

  /// Takes count off the stack at the place, as trading some does, or the
  /// error says there aren't that many there.
  absl::Status Take(const protocol::Place& place, uint32_t count);

  /// Takes the gold away, or the error says there isn't that much.
  absl::Status TakeGold(uint32_t amount);

  /// Throws away all of what's at the place.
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
