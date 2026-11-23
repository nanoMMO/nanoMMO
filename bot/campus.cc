#include "bot/campus.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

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
                      float z) {
  if (faction == 0) {
    return 0;
  }
  uint32_t nearest = 0;
  float best = std::numeric_limits<float>::max();
  for (const protocol::Player& player : seen.players()) {
    const float away = std::hypot(player.x() - x, player.z() - z);
    if (player.id() != seen.you() && player.faction() != 0 &&
        player.faction() != faction &&
        player.motion() != protocol::MOTION_DEAD && away < best) {
      best = away;
      nearest = player.id();
    }
  }
  return nearest;
}

}  // namespace nanommo
