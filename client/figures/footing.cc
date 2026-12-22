#include "client/figures/footing.h"

#include <cmath>
#include <cstdint>
#include <map>
#include <optional>

#include "common/terrain/storeys.h"

namespace nanommo {

namespace {

// In meters between two frames, past which it's a jump.
constexpr float kJump = 2.0f;

}  // namespace

float Footing::HeightOf(uint64_t who, float x, float z, int storey,
                        const Terrain& terrain, float seconds) {
  const Position at{.x = x, .z = z, .storey = storey};
  const Storeys* storeys = terrain.storeys();
  if (storeys == nullptr || !storeys->bounds().Has(x, z)) {
    last_.erase(who);
    return terrain.Height(x, z);
  }
  const float told = terrain.Height(at);
  const auto [found, added] = last_.try_emplace(who);
  Last& last = found->second;
  if (added || std::hypot(x - last.x, z - last.z) > kJump) {
    last.y = told;
    last.doubt = 0.0f;
  }
  const std::optional<Storeys::Footing> near =
      storeys->Find(storey, last.y, x, z, terrain.Height(x, z));
  if (!near || std::abs(near->height - told) < Storeys::kStep) {
    last.y = near ? near->height : told;
    last.doubt = 0.0f;
  } else {
    last.doubt += seconds;
    last.y = last.doubt > kDoubt ? told : near->height;
  }
  last.x = x;
  last.z = z;
  last.asked = true;
  return last.y;
}

void Footing::Tidy() {
  std::erase_if(last_, [](const auto& entry) { return !entry.second.asked; });
  for (auto& [who, last] : last_) {
    last.asked = false;
  }
}

}  // namespace nanommo
