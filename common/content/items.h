#ifndef NANOMMO_COMMON_CONTENT_ITEMS_H_
#define NANOMMO_COMMON_CONTENT_ITEMS_H_

#include <cstdint>
#include <map>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"

#include "common/content/items.pb.h"

namespace nanommo {

/// How many slots each player's bag has.
constexpr uint32_t kBagSlots = 36;

/// The items in the items file, by id.
struct ItemTable {
  std::map<uint32_t, items::Item> by_id;
  /// What each new player starts with.
  std::vector<items::Stack> starting;
};

/// The items in text format, or what's wrong, such as an unknown field, a
/// missing or shared id, parts that don't go together, like a weapon held off
/// the main hand, or a kit item the file lacks.
absl::StatusOr<ItemTable> ParseItems(std::string_view text);

/// How many of the item go in one slot of a bag.
uint32_t StackSize(const items::Item& item);

/// How many are in the stack, which is one when it doesn't say.
uint32_t CountOf(const items::Stack& stack);

/// How rare one of an item is, by how much of what the item can roll this
/// one rolled. An item that rolls nothing is common, as is one that rolled the
/// least, and one that rolled the most of all is epic.
enum class Rarity { kCommon, kUncommon, kRare, kEpic };

/// The rarity of the stack, from its rolls and the item's, below half way
/// up being uncommon and from half way rare.
Rarity RarityOf(const items::Item& item, const items::Stack& stack);

/// The slot's name, as a player would say it, such as "main hand".
std::string_view SlotName(items::Slot slot);

/// Whether the item goes in the slot, which is its own slot, or the off hand
/// for a weapon held as a second one.
bool GoesIn(const items::Item& item, items::Slot slot);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_ITEMS_H_
