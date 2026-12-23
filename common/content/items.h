#ifndef NANOMMO_COMMON_CONTENT_ITEMS_H_
#define NANOMMO_COMMON_CONTENT_ITEMS_H_

#include <cstdint>
#include <map>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"

#include "common/content/items.pb.h"

namespace nanommo {

constexpr uint32_t kBagSlots = 36;

struct ItemTable {
  std::map<uint32_t, items::Item> by_id;
  /// Inventory of a new character.
  std::vector<items::Stack> starting;
};

absl::StatusOr<ItemTable> ParseItems(std::string_view text);

uint32_t StackSize(const items::Item& item);

/// stack.count, where an unset 0 means 1.
uint32_t CountOf(const items::Stack& stack);

/// By the sum of the stat rolls. kCommon is the minimum and kEpic the maximum.
enum class Rarity { kCommon, kUncommon, kRare, kEpic };

Rarity RarityOf(const items::Item& item, const items::Stack& stack);

std::string_view SlotName(items::Slot slot);

/// Weapons also go in the off hand.
bool GoesIn(const items::Item& item, items::Slot slot);

/// Multiplies the height of a jump on it.
inline float LeapOf(const items::Mount& mount) {
  return mount.jump() > 0.0f ? mount.jump() : 1.0f;
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_ITEMS_H_
