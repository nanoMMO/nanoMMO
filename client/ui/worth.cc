#include "client/ui/worth.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>

#include "server/world/levels.h"
#include "server/world/walking.h"

namespace nanommo {

Worth WorthOf(const ItemTable& items, const SkillTable& skills, int level,
              const protocol::Inventory& bag) {
  Worth worth{.runs = kRunSpeed};
  int damage = ExtraDamage(level);
  const items::Weapon* weapon = nullptr;
  const auto add = [&](const items::Modifier& modifier) {
    switch (modifier.stat()) {
      case items::STAT_DAMAGE:
        damage += modifier.amount();
        break;
      case items::STAT_HEALTH:
        worth.health += modifier.amount();
        break;
      case items::STAT_ARMOUR:
        worth.armour += modifier.amount();
        break;
      default:
        break;
    }
  };
  for (const auto& [slot, stack] : bag.worn()) {
    const auto item = items.by_id.find(stack.item());
    if (item == items.by_id.end()) {
      continue;
    }
    std::ranges::for_each(item->second.equip().modifiers(), add);
    std::ranges::for_each(stack.rolls(), add);
    if (item->second.has_weapon()) {
      if (slot == items::SLOT_MAIN_HAND) {
        weapon = &item->second.weapon();
      } else if (slot == items::SLOT_OFF_HAND) {
        damage += static_cast<int>(item->second.weapon().damage()) / 2;
      }
    }
    if (item->second.has_mount()) {
      worth.runs = item->second.mount().run();
      worth.rides = true;
    }
  }
  if (weapon == nullptr) {
    return worth;
  }
  worth.reach = weapon->reach();
  float seconds = 0.0f;
  int sum = 0;
  std::set<uint32_t> swung;
  for (const skills::Skill* swing = FindSkill(skills, skills.attack);
       swing != nullptr && swung.insert(swing->id()).second;
       swing = FindSkill(skills, swing->next())) {
    const float pace =
        swing->effect().pace() > 0.0f ? swing->effect().pace() : 1.0f;
    const auto paced = [pace](auto whole) {
      return static_cast<int>(std::lround(pace * static_cast<float>(whole)));
    };
    const int lands = std::max(paced(weapon->damage()), 1) + paced(damage);
    worth.swings.push_back(lands);
    sum += lands;
    seconds += static_cast<float>(paced(weapon->swing_ms())) / 1000.0f;
  }
  if (seconds > 0.0f) {
    worth.damage_a_second = static_cast<float>(sum) / seconds;
  }
  return worth;
}

}  // namespace nanommo
