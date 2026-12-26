#include "server/world/blights.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <random>
#include <string_view>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// Meters over the sea, and the most height difference per meter.
constexpr float kDry = 0.6f;
constexpr float kSteepest = 0.4f;

// Meters between the borders of two patches.
constexpr float kApart = 40.0f;

float Distance(Place a, Place b) { return std::hypot(a.x - b.x, a.z - b.z); }

// From a segment.
float Distance(Place at, Place from, Place to) {
  const float dx = to.x - from.x;
  const float dz = to.z - from.z;
  const float length = dx * dx + dz * dz;
  const float along =
      length > 0.0f
          ? std::clamp(((at.x - from.x) * dx + (at.z - from.z) * dz) / length,
                       0.0f, 1.0f)
          : 0.0f;
  return Distance(at, {.x = from.x + along * dx, .z = from.z + along * dz});
}

float Pick(const corruption::Range& range, std::mt19937& random) {
  return std::uniform_real_distribution<float>(range.least(),
                                               range.most())(random);
}

std::chrono::nanoseconds Seconds(float seconds) {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::duration<float>(seconds));
}

}  // namespace

const corruption::Ground* GroundOf(const corruption::Corruption& corruption,
                                   std::string_view land) {
  for (const corruption::Ground& ground : corruption.grounds()) {
    if (std::ranges::contains(ground.lands(), land)) {
      return &ground;
    }
  }
  return nullptr;
}

Blights::Blights(corruption::Ground ground, const world::Land& land,
                 std::vector<Circle> clear)
    : ground_(std::move(ground)), clear_(std::move(clear)) {
  for (const world::Road& road : land.roads()) {
    Road& kept = roads_.emplace_back(Road{.half = 0.5f * road.width()});
    for (const world::Place& point : road.through()) {
      kept.through.push_back({.x = point.x(), .z = point.z()});
    }
  }
}

float Blights::FromRoads(Place at) const {
  float closest = std::numeric_limits<float>::infinity();
  for (const Road& road : roads_) {
    for (std::size_t i = 1; i < road.through.size(); ++i) {
      closest =
          std::min(closest, Distance(at, road.through[i - 1], road.through[i]) -
                                road.half);
    }
  }
  return closest;
}

bool Blights::Fits(const Terrain& terrain, Place at, float radius) const {
  const LocalPlace own = terrain.Local(at.x, at.z);
  if (std::max(std::abs(own.x), std::abs(own.z)) > terrain.edge() - radius ||
      !terrain.Walkable(at.x, at.z)) {
    return false;
  }
  float low = terrain.Height(at.x, at.z);
  float high = low;
  constexpr int kRound = 12;
  constexpr int kRings = 3;
  for (int i = 0; i < kRound * kRings; ++i) {
    const float turn = 2.0f * std::numbers::pi_v<float> *
                       static_cast<float>(i) / static_cast<float>(kRound);
    const int ring = 1 + i / kRound;
    const float out = radius * static_cast<float>(ring) / kRings;
    const float height = terrain.Height(at.x + out * std::cos(turn),
                                        at.z + out * std::sin(turn));
    low = std::min(low, height);
    high = std::max(high, height);
  }
  if (low < Terrain::kSeaLevel + kDry ||
      high - low > 2.0f * radius * kSteepest) {
    return false;
  }
  const corruption::Distances& clear = ground_.clear();
  if (terrain.town() > 0.0f &&
      terrain.FromMiddle(at.x, at.z) <
          terrain.TownEdge(at.x, at.z) + clear.town() + radius) {
    return false;
  }
  if (const Crossing& crossing = terrain.shape().crossing;
      crossing.radius > 0.0f &&
      Distance(at, {.x = crossing.x, .z = crossing.z}) <
          crossing.radius + clear.town() + radius) {
    return false;
  }
  if (terrain.FromCrag(at.x, at.z) < clear.buildings() + radius) {
    return false;
  }
  for (const Footprint& building : terrain.footprints()) {
    const float half = building.round
                           ? building.half_x
                           : std::hypot(building.half_x, building.half_z);
    if (Distance(at, {.x = building.x, .z = building.z}) <
        half + clear.buildings() + radius) {
      return false;
    }
  }
  for (const Terminal& terminal : terrain.shape().terminals) {
    if (Distance(at, {.x = terminal.x, .z = terminal.z}) <
        Terminal::kReach + clear.buildings() + radius) {
      return false;
    }
  }
  const float road = FromRoads(at) - radius;
  if (road < clear.roads() ||
      (ground_.near_roads() > 0.0f && road > ground_.near_roads())) {
    return false;
  }
  return std::ranges::none_of(clear_,
                              [&](const Circle& circle) {
                                return Distance(at, circle.middle) <
                                       circle.reach + radius;
                              }) &&
         std::ranges::none_of(patches_, [&](const Blighted& other) {
           return Distance(at, {.x = other.x, .z = other.z}) <
                  other.radius + kApart + radius;
         });
}

std::vector<Shunned> Blights::Around() const {
  std::vector<Shunned> around;
  around.reserve(patches_.size());
  for (const Blighted& patch : patches_) {
    around.push_back(
        {.middle = {.x = patch.x, .z = patch.z}, .reach = patch.radius});
  }
  return around;
}

void Blights::Raise(Place at, float radius, std::mt19937& random) {
  const bool fog = std::ranges::none_of(patches_, &Blighted::fog) &&
                   std::bernoulli_distribution(ground_.fog())(random);
  // To the centimeters of the protocol, for the client to have the same
  // outline.
  const auto rounded = [](float metres) {
    return std::round(100.0f * metres) / 100.0f;
  };
  patches_.push_back({.id = next_++,
                      .x = rounded(at.x),
                      .z = rounded(at.z),
                      .radius = rounded(radius),
                      .fog = fog});
  lives_.push_back({.stays = Seconds(Pick(ground_.stays_s(), random))});
}

void Blights::Step(std::chrono::nanoseconds time, const Terrain& terrain,
                   std::mt19937& random) {
  if (ground_.most() == 0) {
    return;
  }
  const std::chrono::nanoseconds rises = Seconds(ground_.rises_s());
  for (std::size_t i = 0; i < patches_.size();) {
    Life& life = lives_[i];
    life.age += time;
    const std::chrono::nanoseconds left = 2 * rises + life.stays - life.age;
    if (left <= std::chrono::nanoseconds::zero()) {
      patches_.erase(patches_.begin() + static_cast<std::ptrdiff_t>(i));
      lives_.erase(lives_.begin() + static_cast<std::ptrdiff_t>(i));
      continue;
    }
    patches_[i].grown =
        std::min(1.0f, std::chrono::duration<float>(std::min(life.age, left)) /
                           std::chrono::duration<float>(rises));
    ++i;
  }
  if (patches_.size() >= ground_.most()) {
    return;
  }
  if (!rest_) {
    rest_ = Seconds(Pick(ground_.rests_s(), random));
  }
  *rest_ -= time;
  if (*rest_ > std::chrono::nanoseconds::zero()) {
    return;
  }
  // One place per step, until one fits.
  std::uniform_real_distribution<float> across(-terrain.edge(), terrain.edge());
  const LocalPlace own{.x = across(random), .z = across(random)};
  const Place at = terrain.InWorld(own);
  const float radius = Pick(ground_.radius(), random);
  if (Fits(terrain, at, radius)) {
    Raise(at, radius, random);
    rest_.reset();
  }
}

}  // namespace nanommo
