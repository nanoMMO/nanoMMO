#include "common/terrain/lands.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/base/no_destructor.h"

namespace nanommo {

namespace {

// Written once while the content loads, before other threads start.
std::vector<Land>& StoredLands() {
  static absl::NoDestructor<std::vector<Land>> lands;
  return *lands;
}

std::vector<Gate>& StoredGates() {
  static absl::NoDestructor<std::vector<Gate>> gates;
  return *gates;
}

}  // namespace

const std::vector<Land>& Lands() { return StoredLands(); }

const std::vector<Gate>& Gates() { return StoredGates(); }

void SetLands(std::vector<Land> lands, std::vector<Gate> gates) {
  StoredLands() = std::move(lands);
  StoredGates() = std::move(gates);
}

int BattleLand() {
  const std::vector<Land>& lands = Lands();
  for (std::size_t land = 0; land < lands.size(); ++land) {
    if (lands[land].battle) {
      return static_cast<int>(land);
    }
  }
  return -1;
}

int LandNamed(std::string_view name) {
  const std::vector<Land>& lands = Lands();
  for (std::size_t i = 0; i < lands.size(); ++i) {
    if (lands[i].name == name) {
      return static_cast<int>(i);
    }
  }
  return 0;
}

bool IsLand(std::string_view name) {
  return std::ranges::any_of(
      Lands(), [name](const Land& land) { return land.name == name; });
}

const Gate* GateBetween(int land, int to) {
  const auto gate =
      std::ranges::find_if(Gates(), [land, to](const Gate& other) {
        return other.land == land && other.to == to;
      });
  return gate != Gates().end() ? &*gate : nullptr;
}

const Gate* GateInReach(int land, float x, float z, float reach) {
  const Gate* closest = nullptr;
  for (const Gate& gate : Gates()) {
    const float away = std::hypot(x - gate.place.x, z - gate.place.z);
    if (gate.land == land && away <= reach) {
      reach = away;
      closest = &gate;
    }
  }
  return closest;
}

const Gate& Twin(const Gate& gate) {
  // The content checks guarantee a twin.
  return *GateBetween(gate.to, gate.land);
}

const Gate& WayOut(int dungeon) {
  return *std::ranges::find(Gates(), dungeon, &Gate::land);
}

float ArrivalYaw(const Gate& gate, float yaw) {
  return Twin(gate).facing.value_or(yaw);
}

Place Arrival(const Gate& gate, float yaw) {
  const Place& twin = Twin(gate).place;
  const float way = ArrivalYaw(gate, yaw);
  return {.x = twin.x + kArrival * std::sin(way),
          .z = twin.z + kArrival * std::cos(way)};
}

}  // namespace nanommo
