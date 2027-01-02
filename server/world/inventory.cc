#include "server/world/inventory.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>

#include "absl/functional/function_ref.h"
#include "absl/status/status.h"

#include "common/protocol/messages.h"

namespace nanommo {

namespace {

bool IsPlace(const protocol::Place& place) {
  switch (place.where_case()) {
    case protocol::Place::kBag:
      return place.bag() < Inventory::kBagSlots;
    case protocol::Place::kWorn:
      return place.worn() != items::SLOT_NONE &&
             items::Slot_IsValid(place.worn());
    case protocol::Place::WHERE_NOT_SET:
      break;
  }
  return false;
}

// Slot number within the map. The bag and the worn slots are separate maps.
uint32_t Key(const protocol::Place& place) {
  return place.has_bag() ? place.bag() : static_cast<uint32_t>(place.worn());
}

bool SamePlace(const protocol::Place& a, const protocol::Place& b) {
  return a.where_case() == b.where_case() && Key(a) == Key(b);
}

const items::Item* Find(const ItemTable& table, uint32_t id) {
  const auto found = table.by_id.find(id);
  return found != table.by_id.end() ? &found->second : nullptr;
}

absl::Status Nothing() {
  return Refusal(absl::StatusCode::kNotFound, Msg("There's nothing there."));
}

absl::Status NotThatMuchGold() {
  return Refusal(absl::StatusCode::kFailedPrecondition,
                 Msg("You haven't that many aurei."));
}

uint32_t StackSizeOf(const ItemTable& table, uint32_t id) {
  const items::Item* item = Find(table, id);
  return item != nullptr ? StackSize(*item) : 1;
}

// A worn slot takes items made for it, the bag takes all.
absl::Status CheckFits(const ItemTable& table, const items::Stack& stack,
                       const protocol::Place& place) {
  if (!place.has_worn()) {
    return absl::OkStatus();
  }
  const items::Item* item = Find(table, stack.item());
  if (item == nullptr) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't wear that."));
  }
  if (!item->has_equip()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't wear the $0.", Of(*item)));
  }
  if (!GoesIn(*item, place.worn())) {
    // Translators: $1 is the slot, such as "main hand".
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("The $0 goes in the $1 slot.", Of(*item),
                       Of(item->equip().slot())));
  }
  return absl::OkStatus();
}

}  // namespace

Pace PaceOf(const items::Mount& mount) {
  const items::Mount::Wings& wings = mount.wings();
  return {.walk = mount.walk(),
          .run = mount.run(),
          .back = 0.0f,
          .leap = LeapOf(mount),
          .wings = {.ahead = wings.ahead(),
                    .climb = wings.climb(),
                    .sink = wings.sink(),
                    .lasts = wings.lasts()},
          .dash = 0.0f};
}

float RodReach(const ItemTable& table, const protocol::Inventory& carried) {
  float reach = 0.0f;
  for (const auto* slots : {&carried.bag(), &carried.worn()}) {
    for (const auto& [slot, stack] : *slots) {
      const items::Item* item = Find(table, stack.item());
      if (item != nullptr && item->has_rod()) {
        reach = std::max(reach, item->rod().reach());
      }
    }
  }
  return reach;
}

const items::Item* ToolIn(const ItemTable& table,
                          const protocol::Inventory& carried,
                          std::string_view kind) {
  const items::Item* best = nullptr;
  for (const auto* slots : {&carried.bag(), &carried.worn()}) {
    for (const auto& [slot, stack] : *slots) {
      const items::Item* item = Find(table, stack.item());
      if (item != nullptr && item->tool().kind() == kind &&
          (best == nullptr || SpeedOf(*item) > SpeedOf(*best))) {
        best = item;
      }
    }
  }
  return best;
}

std::optional<uint32_t> PotionFor(
    const ItemTable& table, const protocol::Inventory& carried, int missing,
    absl::FunctionRef<bool(uint32_t slot, uint32_t item)> ready) {
  std::optional<uint32_t> best;
  int given = 0;
  for (uint32_t slot = 0; slot < kBagSlots; ++slot) {
    const auto stack = carried.bag().find(slot);
    if (stack == carried.bag().end()) {
      continue;
    }
    const items::Item* item = Find(table, stack->second.item());
    const int heal = item != nullptr ? static_cast<int>(item->use().heal()) : 0;
    if (heal == 0 || !ready(slot, stack->second.item())) {
      continue;
    }
    const bool better =
        given < missing ? heal > given : heal >= missing && heal < given;
    if (!best || better) {
      best = slot;
      given = heal;
    }
  }
  return best;
}

uint64_t NewSerial() {
  // Not from the world's generator, since two copies can have the same seed.
  std::random_device device;
  return uint64_t{device()} << 32 | device();
}

const items::Stack* Inventory::At(const protocol::Place& place) const {
  if (!IsPlace(place)) {
    return nullptr;
  }
  const auto& slots = place.has_bag() ? items_.bag() : items_.worn();
  const auto found = slots.find(Key(place));
  return found != slots.end() ? &found->second : nullptr;
}

items::Stack* Inventory::MutableAt(const protocol::Place& place) {
  if (!IsPlace(place)) {
    return nullptr;
  }
  auto& slots =
      place.has_bag() ? *items_.mutable_bag() : *items_.mutable_worn();
  const auto found = slots.find(Key(place));
  return found != slots.end() ? &found->second : nullptr;
}

void Inventory::Put(const protocol::Place& place, items::Stack stack) {
  auto& slots =
      place.has_bag() ? *items_.mutable_bag() : *items_.mutable_worn();
  slots[Key(place)] = std::move(stack);
}

void Inventory::Clear(const protocol::Place& place) {
  auto& slots =
      place.has_bag() ? *items_.mutable_bag() : *items_.mutable_worn();
  slots.erase(Key(place));
}

std::optional<uint32_t> Inventory::EmptySlot() const {
  for (uint32_t slot = 0; slot < kBagSlots; ++slot) {
    if (!items_.bag().contains(slot)) {
      return slot;
    }
  }
  return std::nullopt;
}

std::optional<protocol::Place> Inventory::InTheWay(
    const ItemTable& table, const items::Item& item,
    const protocol::Place& place) const {
  if (!place.has_worn()) {
    return std::nullopt;
  }
  const bool main = place.worn() == items::SLOT_MAIN_HAND;
  if (!main && place.worn() != items::SLOT_OFF_HAND) {
    return std::nullopt;
  }
  const protocol::Place other =
      nanommo::Worn(main ? items::SLOT_OFF_HAND : items::SLOT_MAIN_HAND);
  const items::Stack* there = At(other);
  if (there == nullptr) {
    return std::nullopt;
  }
  const items::Item* worn = Find(table, there->item());
  const bool both = main ? item.equip().two_handed()
                         : worn != nullptr && worn->equip().two_handed();
  return both ? std::optional(other) : std::nullopt;
}

void Inventory::FreeOffHand(const ItemTable& table) {
  const protocol::Place main = nanommo::Worn(items::SLOT_MAIN_HAND);
  const items::Stack* held = At(main);
  const items::Item* item =
      held != nullptr ? Find(table, held->item()) : nullptr;
  const std::optional<uint32_t> room = EmptySlot();
  if (item == nullptr || !room) {
    return;
  }
  if (const std::optional<protocol::Place> other =
          InTheWay(table, *item, main)) {
    Put(InBag(*room), *At(*other));
    Clear(*other);
    Changed();
  }
}

uint32_t Inventory::Add(const ItemTable& table, const items::Stack& stack) {
  uint32_t left = CountOf(stack);
  const items::Item* item = Find(table, stack.item());
  if (item == nullptr) {
    return left;
  }
  const uint32_t before = left;
  const uint32_t size = StackSize(*item);
  auto& bag = *items_.mutable_bag();
  if (size > 1) {
    for (uint32_t slot = 0; slot < kBagSlots && left > 0; ++slot) {
      const auto found = bag.find(slot);
      if (found != bag.end() && found->second.item() == stack.item() &&
          found->second.count() < size) {
        const uint32_t onto = std::min(left, size - found->second.count());
        found->second.set_count(found->second.count() + onto);
        left -= onto;
      }
    }
  }
  for (uint32_t slot = 0; slot < kBagSlots && left > 0; ++slot) {
    if (!bag.contains(slot)) {
      items::Stack put = stack;
      put.set_count(std::min(left, size));
      left -= put.count();
      bag[slot] = std::move(put);
    }
  }
  if (left < before) {
    Changed();
  }
  return left;
}

void Inventory::Number(const ItemTable& table) {
  bool numbered = false;
  for (auto* slots : {items_.mutable_bag(), items_.mutable_worn()}) {
    for (auto& [slot, stack] : *slots) {
      if (stack.serial() == 0 && StackSizeOf(table, stack.item()) == 1) {
        stack.set_serial(NewSerial());
        numbered = true;
      }
    }
  }
  if (numbered) {
    Changed();
  }
}

uint32_t Inventory::AddGold(uint32_t amount) {
  const uint32_t room = kMostGold > gold() ? kMostGold - gold() : 0;
  const uint32_t added = std::min(amount, room);
  if (added > 0) {
    items_.set_gold(gold() + added);
    Changed();
  }
  return amount - added;
}

bool Inventory::Wear(const ItemTable& table, const items::Stack& stack) {
  const items::Item* item = Find(table, stack.item());
  if (item == nullptr || !item->has_equip() ||
      At(nanommo::Worn(item->equip().slot())) != nullptr ||
      InTheWay(table, *item, nanommo::Worn(item->equip().slot()))) {
    return false;
  }
  items::Stack worn = stack;
  worn.set_count(1);
  Put(nanommo::Worn(item->equip().slot()), std::move(worn));
  Changed();
  return true;
}

absl::Status Inventory::Move(const ItemTable& table,
                             const protocol::Place& from,
                             const protocol::Place& to, uint32_t count) {
  if (!IsPlace(from) || !IsPlace(to)) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("There's no such place."));
  }
  items::Stack* moving = MutableAt(from);
  if (moving == nullptr) {
    return Nothing();
  }
  if (SamePlace(from, to)) {
    return absl::OkStatus();
  }
  if (const absl::Status fits = CheckFits(table, *moving, to); !fits.ok()) {
    return fits;
  }
  const uint32_t all = moving->count();
  const uint32_t moved = count == 0 ? all : std::min(count, all);
  items::Stack* there = MutableAt(to);
  // A swap can also put what was in the bag in the hand.
  const items::Stack* worn = to.has_worn() ? moving : there;
  const items::Item* item =
      worn != nullptr ? Find(table, worn->item()) : nullptr;
  std::optional<protocol::Place> other =
      item != nullptr ? InTheWay(table, *item, to.has_worn() ? to : from)
                      : std::nullopt;
  if (other && SamePlace(*other, from)) {
    other.reset();
  }
  if (other && !EmptySlot() && !(from.has_bag() && there == nullptr)) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("There's no room in your bag for the $0.",
                       Of(*Find(table, At(*other)->item()))));
  }
  if (there == nullptr) {
    items::Stack part = *moving;
    part.set_count(moved);
    moving->set_count(all - moved);
    if (moving->count() == 0) {
      Clear(from);
    }
    Put(to, std::move(part));
  } else if (there->item() == moving->item() &&
             StackSizeOf(table, there->item()) > 1) {
    const uint32_t size = StackSizeOf(table, there->item());
    const uint32_t room = size > there->count() ? size - there->count() : 0;
    if (room == 0) {
      return Refusal(absl::StatusCode::kFailedPrecondition,
                     Msg("That stack is full."));
    }
    const uint32_t onto = std::min(moved, room);
    there->set_count(there->count() + onto);
    moving->set_count(all - onto);
    if (moving->count() == 0) {
      Clear(from);
    }
  } else {
    if (moved < all) {
      return Refusal(absl::StatusCode::kFailedPrecondition,
                     Msg("Only a whole stack can swap places."));
    }
    if (const absl::Status fits = CheckFits(table, *there, from); !fits.ok()) {
      return fits;
    }
    std::swap(*moving, *there);
  }
  if (const std::optional<uint32_t> room = EmptySlot(); other && room) {
    Put(InBag(*room), *At(*other));
    Clear(*other);
  }
  Changed();
  return absl::OkStatus();
}

absl::Status Inventory::TakeOne(const protocol::Place& place) {
  items::Stack* stack = MutableAt(place);
  if (stack == nullptr) {
    return Nothing();
  }
  if (stack->count() > 1) {
    stack->set_count(stack->count() - 1);
  } else {
    Clear(place);
  }
  Changed();
  return absl::OkStatus();
}

absl::Status Inventory::Take(const protocol::Place& place, uint32_t count) {
  items::Stack* stack = MutableAt(place);
  if (stack == nullptr || stack->count() < count) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There aren't that many there."));
  }
  if (stack->count() > count) {
    stack->set_count(stack->count() - count);
  } else {
    Clear(place);
  }
  Changed();
  return absl::OkStatus();
}

absl::Status Inventory::ReserveGold(uint32_t amount) {
  if (reserved_gold_ != 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're doing that too fast."));
  }
  if (amount > gold()) {
    return NotThatMuchGold();
  }
  reserved_gold_ = amount;
  return absl::OkStatus();
}

void Inventory::SettleGold(bool spent) {
  const uint32_t reserved = std::exchange(reserved_gold_, 0);
  if (spent && reserved > 0) {
    items_.set_gold(gold() - reserved);
    Changed();
  }
}

absl::Status Inventory::TakeGold(uint32_t amount) {
  if (amount > gold() - reserved_gold_) {
    return NotThatMuchGold();
  }
  if (amount > 0) {
    items_.set_gold(gold() - amount);
    Changed();
  }
  return absl::OkStatus();
}

absl::Status Inventory::PutInBank(uint32_t guild, uint32_t gold) {
  if (items_.bank_moves_size() >= kMostBankMoves) {
    return Refusal(absl::StatusCode::kResourceExhausted,
                   Msg("The bank is still counting what you put in before."));
  }
  const absl::Status taken = TakeGold(gold);
  if (taken.ok()) {
    protocol::BankMove& move = *items_.add_bank_moves();
    move.set_id(NewSerial());
    move.set_guild(guild);
    move.set_gold(gold);
  }
  return taken;
}

bool Inventory::TakePayout(uint64_t id, uint32_t gold) {
  if (std::ranges::find(items_.bank_moves(), id, &protocol::BankMove::id) !=
      items_.bank_moves().end()) {
    return true;
  }
  if (gold > kMostGold || this->gold() > kMostGold - gold) {
    return false;
  }
  AddGold(gold);
  protocol::BankMove& move = *items_.add_bank_moves();
  move.set_id(id);
  move.set_gold(gold);
  return true;
}

void Inventory::Settle(const std::set<uint64_t>& moves) {
  google::protobuf::RepeatedPtrField<protocol::BankMove>& waiting =
      *items_.mutable_bank_moves();
  waiting.erase(std::remove_if(waiting.begin(), waiting.end(),
                               [&moves](const protocol::BankMove& move) {
                                 return moves.contains(move.id());
                               }),
                waiting.end());
}

absl::Status Inventory::Destroy(const protocol::Place& place) {
  if (At(place) == nullptr) {
    return Nothing();
  }
  Clear(place);
  Changed();
  return absl::OkStatus();
}

}  // namespace nanommo
