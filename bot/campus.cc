#include "bot/campus.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "bot/factions.h"
#include "terrain/lands.h"

namespace nanommo {

uint32_t FactionOf(const protocol::World& seen) {
  for (const protocol::Player& player : seen.players()) {
    if (player.id() == seen.you()) {
      return player.faction();
    }
  }
  return 0;
}

std::optional<Errand> March(const Content& content, const protocol::World& seen,
                            int land) {
  if (seen.battle().left() <= kLastMarch || kLands[land].battle) {
    return std::nullopt;
  }
  std::optional<Errand> march = Oath(content, FactionOf(seen), seen, land);
  if (march) {
    march->kind = Errand::Kind::kMarch;
  }
  return march;
}

uint32_t NearestRival(uint32_t faction, const protocol::World& seen, float x,
                      float z, float within) {
  if (faction == 0) {
    return 0;
  }
  uint32_t nearest = 0;
  float best = within;
  for (const protocol::Player& player : seen.players()) {
    const float away = std::hypot(player.x() - x, player.z() - z);
    if (player.id() != seen.you() && player.faction() != 0 &&
        player.faction() != faction &&
        player.motion() != protocol::MOTION_DEAD && away <= best) {
      best = away;
      nearest = player.id();
    }
  }
  return nearest;
}

uint32_t Objective(uint32_t faction, const protocol::World& seen,
                   uint32_t number) {
  if (faction == 0) {
    return 0;
  }
  std::vector<uint32_t> bosses;
  for (const protocol::Monster& monster : seen.monsters()) {
    if (monster.phase() != 0 && monster.faction() != faction &&
        monster.motion() != protocol::MOTION_DEAD) {
      bosses.push_back(monster.id());
    }
  }
  if (bosses.empty()) {
    return 0;
  }
  std::ranges::sort(bosses);
  // Two numbers in a row go for the same boss, one that defends and one that
  // doesn't, so that each has bots of both kinds.
  return bosses[(number / 2) % bosses.size()];
}

}  // namespace nanommo
