#include "client/ui/gear_change.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"

#include "client/i18n/translations.h"
#include "client/ui/worth.h"
#include "common/protocol/places.h"

namespace nanommo {

namespace {

protocol::Inventory Wearing(const ItemTable& items, const items::Item& item,
                            const protocol::Inventory& bag,
                            const items::Stack& stack) {
  protocol::Inventory after;
  *after.mutable_worn() = bag.worn();
  const items::Slot slot = WornPlace(items, item, bag).worn();
  if (item.equip().two_handed()) {
    after.mutable_worn()->erase(items::SLOT_OFF_HAND);
  } else if (slot == items::SLOT_OFF_HAND && TwoHanded(items, bag) != nullptr) {
    after.mutable_worn()->erase(items::SLOT_MAIN_HAND);
  }
  (*after.mutable_worn())[slot] = stack;
  return after;
}

class Changes {
 public:
  void Tenths(float change, const char* what) {
    if (std::abs(change) >= 0.05f) {
      Add(absl::StrFormat("%+.1f ", change), what, change > 0.0f);
    }
  }
  void Whole(int change, const char* what) {
    if (change != 0) {
      Add(absl::StrFormat("%+d ", change), what, change > 0);
    }
  }
  void Percent(int change, const char* what) {
    if (change != 0) {
      Add(absl::StrFormat("%+d%% ", change), what, change > 0);
    }
  }
  std::vector<GearChange> Take() { return std::move(changes_); }

 private:
  void Add(const std::string& amount, const char* what, bool better) {
    changes_.push_back({.words = absl::StrCat(amount, what), .better = better});
  }

  std::vector<GearChange> changes_;
};

}  // namespace

const items::Item* TwoHanded(const ItemTable& items,
                             const protocol::Inventory& bag) {
  const auto held = bag.worn().find(items::SLOT_MAIN_HAND);
  if (held == bag.worn().end()) {
    return nullptr;
  }
  const auto item = items.by_id.find(held->second.item());
  return item != items.by_id.end() && item->second.equip().two_handed()
             ? &item->second
             : nullptr;
}

protocol::Place WornPlace(const ItemTable& items, const items::Item& item,
                          const protocol::Inventory& bag) {
  const bool second = item.has_weapon() && !item.equip().two_handed() &&
                      TwoHanded(items, bag) == nullptr &&
                      bag.worn().contains(items::SLOT_MAIN_HAND) &&
                      !bag.worn().contains(items::SLOT_OFF_HAND);
  return Worn(second ? items::SLOT_OFF_HAND : item.equip().slot());
}

std::vector<GearChange> ChangesWith(const Content& content, int level,
                                    const protocol::Inventory& bag,
                                    const items::Stack& stack) {
  const auto item = content.items.by_id.find(stack.item());
  if (item == content.items.by_id.end() || !item->second.has_equip()) {
    return {};
  }
  const Worth was = WorthOf(content, level, bag);
  const Worth is =
      WorthOf(content, level, Wearing(content.items, item->second, bag, stack));
  Changes changes;
  changes.Tenths(is.damage_a_second - was.damage_a_second,
                 Tr("damage a second"));
  changes.Tenths(is.reach - was.reach, Tr("meters of reach"));
  changes.Whole(is.armor - was.armor, Tr("armor"));
  changes.Whole(is.health - was.health, Tr("health"));
  changes.Percent(
      static_cast<int>(std::lround(100.0f * (is.critical - was.critical))),
      Tr("chance of a critical hit"));
  changes.Percent(is.accuracy - was.accuracy, Tr("accuracy"));
  changes.Percent(is.dodge - was.dodge, Tr("dodge"));
  changes.Tenths(is.runs - was.runs, Tr("meters a second, riding"));
  return changes.Take();
}

bool AllBetter(std::span<const GearChange> changes) {
  return !changes.empty() && std::ranges::all_of(changes, &GearChange::better);
}

}  // namespace nanommo
