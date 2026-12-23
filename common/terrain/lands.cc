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

bool InGate(const Gate& gate, float x, float z) {
  return std::hypot(x - gate.place.x, z - gate.place.z) < kGateRadius;
}

const Gate& Twin(const Gate& gate) {
  // The content checks guarantee a twin.
  return *std::ranges::find_if(Gates(), [&gate](const Gate& other) {
    return other.land == gate.to && other.to == gate.land;
  });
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
