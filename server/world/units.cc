#include "server/world/units.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "common/content/skills.h"
#include "common/protocol/messages.h"
#include "server/world/levels.h"

namespace nanommo {

int FightingLevel(const Player& player) {
  return player.fights_at != 0 ? player.fights_at
                               : LevelFor(player.experience).number;
}

int MaxHealthOf(const Player& player) {
  return MaxHealth(FightingLevel(player)) + player.stats.health;
}

int HealthOffTheField(const Player& player, int health) {
  const int most =
      MaxHealth(LevelFor(player.experience).number) + player.stats.health;
  return std::max(health * most / MaxHealthOf(player), 1);
}

Part Of(const Npc& npc) {
  protocol::Arg arg;
  arg.set_npc(npc.kind);
  return {.arg = std::move(arg), .english = npc.name};
}

uint32_t MainHandOf(const Player& player) {
  const items::Stack* held = player.inventory.At(Worn(items::SLOT_MAIN_HAND));
  return held != nullptr ? held->item() : 0;
}

std::vector<uint32_t> WornOf(const Player& player) {
  std::vector<uint32_t> worn;
  for (const items::Slot slot :
       {items::SLOT_OFF_HAND, items::SLOT_HEAD, items::SLOT_BODY,
        items::SLOT_LEGS, items::SLOT_FEET, items::SLOT_PET, items::SLOT_BACK,
        items::SLOT_MOUNT}) {
    if (slot == items::SLOT_MOUNT && !player.riding) {
      continue;
    }
    if (const items::Stack* item = player.inventory.At(Worn(slot))) {
      worn.push_back(item->item());
    }
  }
  return worn;
}

}  // namespace nanommo
