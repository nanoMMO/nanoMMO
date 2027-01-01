#include "common/content/items.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"

#include "common/content/checks.h"
#include "common/content/figures.h"
#include "common/content/plants.h"
#include "common/content/text.h"
#include "common/content/weapons.h"

namespace nanommo {

namespace {

void DyeAll(google::protobuf::Message& message,
            const std::map<uint32_t, uint32_t>& dyes,
            std::set<uint32_t>& used) {
  using Field = google::protobuf::FieldDescriptor;
  const google::protobuf::Reflection& reflection = *message.GetReflection();
  std::vector<const Field*> fields;
  reflection.ListFields(message, &fields);
  for (const Field* field : fields) {
    if (field->cpp_type() == Field::CPPTYPE_UINT32 && !field->is_repeated()) {
      const auto dye = dyes.find(reflection.GetUInt32(message, field));
      if (dye != dyes.end()) {
        reflection.SetUInt32(&message, field, dye->second);
        used.insert(dye->first);
      }
    } else if (field->cpp_type() == Field::CPPTYPE_MESSAGE) {
      if (!field->is_repeated()) {
        DyeAll(*reflection.MutableMessage(&message, field), dyes, used);
        continue;
      }
      for (int k = 0; k < reflection.FieldSize(message, field); ++k) {
        DyeAll(*reflection.MutableRepeatedMessage(&message, field, k), dyes,
               used);
      }
    }
  }
}

void MakeOf(figures::Surface surface,
            google::protobuf::RepeatedPtrField<figures::Part>& parts) {
  for (figures::Part& part : parts) {
    if (part.surface() == figures::BARE) {
      part.set_surface(surface);
    }
  }
}

// Fills in the surface of each part that is worn.
void MakeOf(items::Look& look) {
  const figures::Surface surface =
      look.surface() == figures::BARE ? figures::CLOTH : look.surface();
  MakeOf(surface, *look.mutable_parts());
  MakeOf(surface, *look.mutable_hood());
  look.clear_surface();
}

// Gives an item the parts of the one it's cut like. An item with a lower id
// already has the parts of another one.
absl::Status CutLike(const std::map<uint32_t, items::Item>& by_id,
                     items::Item& item) {
  const auto like = by_id.find(item.look().cut());
  if (like == by_id.end() || like->second.look().cut() != 0) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", item.name(), " is cut like item ",
                     item.look().cut(), ", which can't be copied"));
  }
  items::Look& look = *item.mutable_look();
  std::map<uint32_t, uint32_t> dyes;
  for (const items::Dye& dye : look.dyes()) {
    dyes[dye.from()] = dye.to();
  }
  items::Look cut;
  *cut.mutable_parts() = like->second.look().parts();
  *cut.mutable_hood() = like->second.look().hood();
  std::set<uint32_t> used;
  DyeAll(cut, dyes, used);
  for (const auto& [from, to] : dyes) {
    if (!used.contains(from)) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", item.name(), " dyes the color 0x", absl::Hex(from),
          ", which the ", like->second.name(), " doesn't have"));
    }
  }
  cut.mutable_parts()->MergeFrom(look.parts());
  look.mutable_parts()->Swap(cut.mutable_parts());
  look.mutable_hood()->Swap(cut.mutable_hood());
  look.set_covers_hair(look.covers_hair() || like->second.look().covers_hair());
  look.set_tucks_hair(look.tucks_hair() || like->second.look().tucks_hair());
  look.clear_cut();
  look.clear_dyes();
  return absl::OkStatus();
}

absl::Status CheckParts(const items::Item& item) {
  const std::string& name = item.name();
  if (item.has_weapon() && item.equip().slot() != items::SLOT_MAIN_HAND) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name, " is a weapon, so it's held in the main hand"));
  }
  if (item.has_equip() && item.equip().slot() == items::SLOT_NONE) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", name, " is worn, but has no slot to be worn in"));
  }
  if (item.equip().two_handed() &&
      (item.equip().slot() != items::SLOT_MAIN_HAND ||
       !item.look().has_second_grip())) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name,
        " is two-handed, which needs the main hand and a second_grip"));
  }
  // Equipment and items with rolls are unique and can't stack.
  if (StackSize(item) > 1 && (item.has_equip() || !item.rolls().empty())) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name, " stacks, so it can't be worn, or have rolls"));
  }
  for (const items::Modifier& modifier : item.equip().modifiers()) {
    if (modifier.stat() == items::STAT_NONE) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " adds to no stat"));
    }
  }
  for (const auto& parts :
       {item.look().parts(), item.look().hood(), item.mount().tack()}) {
    for (const figures::Part& part : parts) {
      const absl::Status checked = CheckPart(part);
      if (!checked.ok()) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", name, "'s look: ", checked.message()));
      }
    }
  }
  if (const absl::Status checked = CheckWeaponLook(item.look());
      !checked.ok()) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", name, "'s look: ", checked.message()));
  }
  if (item.look().has_plant()) {
    if (const absl::Status checked = CheckPlantLook(item.look().plant());
        !checked.ok()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, "'s look: ", checked.message()));
    }
  }
  if (item.has_tool() &&
      (item.tool().kind().empty() || item.tool().speed() < 0.0f)) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name, " is a tool, which needs a kind and no negative speed"));
  }
  const items::Cloak& cloak = item.look().cloak();
  if (item.look().has_cloak() != (item.equip().slot() == items::SLOT_BACK)) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", name, " needs both a cloak and the back slot"));
  }
  if (item.look().has_cloak() &&
      (cloak.length() <= 0.0f || cloak.width() <= 0.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", name, " is a cloak with no size"));
  }
  for (const items::Roll& roll : item.rolls()) {
    if (roll.stat() == items::STAT_NONE || roll.min() > roll.max()) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " rolls from ", roll.min(), " to ",
                       roll.max(), " on ", items::Stat_Name(roll.stat())));
    }
  }
  return absl::OkStatus();
}

}  // namespace

absl::StatusOr<ItemTable> ParseItems(std::string_view text) {
  items::Items file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  absl::StatusOr<std::map<uint32_t, items::Item>> by_id = ById(file.items());
  if (!by_id.ok()) {
    return by_id.status();
  }
  for (auto& [id, item] : *by_id) {
    if (!item.look().parts().empty()) {
      MakeOf(*item.mutable_look());
    }
  }
  for (auto& [id, item] : *by_id) {
    if (item.look().cut() != 0) {
      const absl::Status cut = CutLike(*by_id, item);
      if (!cut.ok()) {
        return cut;
      }
    }
    const absl::Status checked = CheckParts(item);
    if (!checked.ok()) {
      return checked;
    }
    if (std::ranges::find(file.retired(), id) != file.retired().end()) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the ", item.name(), " has the id ", id, ", which is retired"));
    }
  }
  ItemTable table{.by_id = *std::move(by_id),
                  .starting = {file.starting().begin(), file.starting().end()}};
  for (const items::Stack& stack : table.starting) {
    const auto item = table.by_id.find(stack.item());
    if (item == table.by_id.end()) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no item ", stack.item(), " to start with"));
    }
    if (CountOf(stack) > StackSize(item->second)) {
      return absl::InvalidArgumentError(
          absl::StrCat("a new player starts with ", CountOf(stack), " of the ",
                       item->second.name(), ", which don't fit in a slot"));
    }
  }
  return table;
}

uint32_t StackSize(const items::Item& item) {
  return std::max(item.stack(), 1u);
}

uint32_t CountOf(const items::Stack& stack) {
  return std::max(stack.count(), 1u);
}

Rarity RarityOf(const items::Item& item, const items::Stack& stack) {
  int32_t least = 0;
  int32_t most = 0;
  for (const items::Roll& roll : item.rolls()) {
    least += roll.min();
    most += roll.max();
  }
  int32_t rolled = 0;
  for (const items::Modifier& roll : stack.rolls()) {
    rolled += roll.amount();
  }
  if (most <= least || rolled <= least) {
    return Rarity::kCommon;
  }
  if (rolled >= most) {
    return Rarity::kEpic;
  }
  return 2 * (rolled - least) < most - least ? Rarity::kUncommon
                                             : Rarity::kRare;
}

std::string_view SlotName(items::Slot slot) {
  switch (slot) {
    case items::SLOT_MAIN_HAND:
      return "main hand";
    case items::SLOT_OFF_HAND:
      return "off hand";
    case items::SLOT_HEAD:
      return "head";
    case items::SLOT_BODY:
      return "body";
    case items::SLOT_LEGS:
      return "legs";
    case items::SLOT_FEET:
      return "feet";
    case items::SLOT_PET:
      return "pet";
    case items::SLOT_BACK:
      return "back";
    case items::SLOT_MOUNT:
      return "mount";
    default:
      return "nowhere";
  }
}

bool GoesIn(const items::Item& item, items::Slot slot) {
  return item.has_equip() &&
         (item.equip().slot() == slot ||
          (item.has_weapon() && !item.equip().two_handed() &&
           slot == items::SLOT_OFF_HAND));
}

}  // namespace nanommo
