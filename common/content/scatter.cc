#include "common/content/scatter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string_view>
#include <vector>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Meters up per meter along.
constexpr float kSteepest = 0.8f;
constexpr float kSteepestRock = 1.4f;

float Ramp(float value, float from, float to) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

/// How far from its middle a plant lies on the ground, and by how much that may
/// bend away under it, in meters, or 0 for one that stands.
struct Lying {
  float reach = 0.0f;
  float bend = 0.0f;
};

Lying LyingOf(const world::Plant& plant) {
  if (plant.has_crack()) {
    return {.reach = 0.5f * UsualSize(plant), .bend = 0.03f};
  }
  if (plant.has_litter()) {
    return {.reach = 0.5f * plant.litter().across(), .bend = 0.04f};
  }
  if (plant.has_log() && !plant.log().standing()) {
    return {.reach = 0.5f * UsualSize(plant), .bend = 0.12f};
  }
  return {};
}

}  // namespace

uint32_t SeedOf(std::string_view name) {
  uint32_t hash = 2166136261u;
  for (const char letter : name) {
    hash = (hash ^ static_cast<unsigned char>(letter)) * 16777619u;
  }
  return hash;
}

float UsualSize(const world::Plant& plant) {
  return plant.size().smallest() + 0.5f * plant.size().spread();
}

NoiseOrigin OriginOf(const Terrain& terrain) {
  return {.seed = terrain.seed(), .middle = terrain.middle()};
}

Scatter::Scatter(const Terrain& terrain, const world::Plant& plant)
    : Scatter(terrain, plant, OriginOf(terrain)) {}

Scatter::Scatter(const Terrain& terrain, const world::Plant& plant,
                 const NoiseOrigin& origin)
    : terrain_(&terrain),
      plant_(&plant),
      origin_(origin),
      seed_(origin.seed + SeedOf(plant.name())),
      across_(static_cast<int>(2.0f * terrain.half_size() / plant.spacing())) {
  if (plant.drift() <= 0.0f) {
    return;
  }
  // The quantile of the noise that `drifts` of the land is over.
  constexpr int kSamples = 48;
  std::vector<float> values;
  values.reserve(kSamples * kSamples);
  for (int j = 0; j < kSamples; ++j) {
    for (int i = 0; i < kSamples; ++i) {
      values.push_back(Fractal(seed_, 0.43f * static_cast<float>(i),
                               0.43f * static_cast<float>(j), 2));
    }
  }
  const auto place = static_cast<std::size_t>(
      (1.0f - plant.drifts()) * static_cast<float>(values.size() - 1));
  std::ranges::nth_element(values, values.begin() + place);
  over_ = values[place];
}

float Scatter::DensityAt(float x, float z, ToTree to_tree) const {
  const float height = BeltHeight(*terrain_, terrain_->Height(x, z));
  if (height < plant_->lowest() || height > plant_->highest()) {
    return 0.0f;
  }
  // Below 0 inside a trunk.
  const float tree = to_tree(x, z);
  if (tree < plant_->nearest() ||
      (plant_->furthest() > 0.0f && tree > plant_->furthest())) {
    return 0.0f;
  }
  if (plant_->drift() <= 0.0f) {
    return 1.0f;
  }
  constexpr float kHem = 0.14f;
  const LocalPlace own = origin_.Local(x, z);
  return Ramp(
      Fractal(seed_, own.x / plant_->drift(), own.z / plant_->drift(), 2),
      over_ - kHem, over_ + kHem);
}

Place Scatter::At(float i, float j) const {
  const float half = terrain_->half_size();
  return {.x = origin_.middle.x - half + i * plant_->spacing(),
          .z = origin_.middle.z - half + j * plant_->spacing()};
}

bool Scatter::Grows(int i, int j) const {
  // In meters, for the rounding of a height between corners.
  constexpr float kSpare = 0.001f;
  const auto column = static_cast<float>(i);
  const auto row = static_cast<float>(j);
  const Place least = At(column, row);
  const Place most = At(column + kStretch, row + 1.0f);
  const Terrain::Heights heights = terrain_->HeightsIn(least, most);
  return BeltHeight(*terrain_, heights.highest) + kSpare >= plant_->lowest() &&
         BeltHeight(*terrain_, heights.lowest) - kSpare <= plant_->highest() &&
         terrain_->HasGroundIn(least, most);
}

std::optional<Sprout> Scatter::In(int i, int j, ToTree to_tree,
                                  Room room) const {
  const auto roll = [&](uint32_t die) {
    return static_cast<float>(Hash(seed_ + die, i, j) >> 8) / 16777216.0f;
  };
  const float chance = roll(1);
  if (chance >= plant_->share()) {
    return std::nullopt;
  }
  const Terrain& terrain = *terrain_;
  const auto [x, z] =
      At(static_cast<float>(i) + roll(2), static_cast<float>(j) + roll(3));
  if (chance >= plant_->share() * DensityAt(x, z, to_tree) * room(x, z)) {
    return std::nullopt;
  }
  const float usual = UsualSize(*plant_);
  const Lying lying = LyingOf(*plant_);
  const float reach = std::max({0.5f, 0.4f * usual, lying.reach});
  const float west = terrain.Height(x - reach, z);
  const float east = terrain.Height(x + reach, z);
  const float north = terrain.Height(x, z - reach);
  const float south = terrain.Height(x, z + reach);
  Sprout sprout{.x = x,
                .z = z,
                .east = (east - west) / (2.0f * reach),
                .south = (south - north) / (2.0f * reach)};
  if (std::hypot(sprout.east, sprout.south) >
      (plant_->has_crystals() ? kSteepestRock : kSteepest)) {
    return std::nullopt;
  }
  const float middle = 2.0f * terrain.Height(x, z);
  if (lying.reach > 0.0f &&
      std::max(std::abs(east + west - middle),
               std::abs(south + north - middle)) > 2.0f * lying.bend) {
    return std::nullopt;
  }
  sprout.scale =
      (plant_->size().smallest() + plant_->size().spread() * roll(4)) / usual;
  sprout.yaw = kTurn * roll(5);
  sprout.dice = roll(6);
  sprout.tint = roll(7);
  return sprout;
}

}  // namespace nanommo
