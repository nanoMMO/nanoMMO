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
  /// What each new player starts with.
  std::vector<items::Stack> starting;
};

absl::StatusOr<ItemTable> ParseItems(std::string_view text);

uint32_t StackSize(const items::Item& item);

/// One when the stack doesn't say.
uint32_t CountOf(const items::Stack& stack);

/// How much of what the item can roll this one rolled.
enum class Rarity { kCommon, kUncommon, kRare, kEpic };

Rarity RarityOf(const items::Item& item, const items::Stack& stack);

std::string_view SlotName(items::Slot slot);

/// True for the off hand too, for a weapon held as a second one.
bool GoesIn(const items::Item& item, items::Slot slot);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_ITEMS_H_
