#include "common/terrain/bridges.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// Meters.
constexpr float kPiece = 0.5f;
constexpr float kRailPiece = 1.0f;
constexpr float kRailHalf = 0.05f;
// The deck reaches past the middle of the rail.
constexpr float kPastRail = 0.1f;
// Headroom under the deck, below which the ground is closed.
constexpr float kHeadroom = Storeys::kHead + 0.1f;
// Keeps the deck above the ground at its ends.
constexpr float kPlank = 0.02f;
constexpr float kPilesApart = 3.5f;
constexpr float kLeastPile = 0.9f;

// Fraction of the length that a ramp takes.
constexpr float kRamp = 0.32f;

float Shape(Bridge::Style style, float t) {
  if (style == Bridge::Style::kArch) {
    return 4.0f * t * (1.0f - t);
  }
  // Averaged over a short stretch, which rounds the corners.
  constexpr float kRound = 0.05f;
  float sum = 0.0f;
  for (const float at : {t - kRound, t, t + kRound}) {
    sum += std::clamp(std::min(at, 1.0f - at) / kRamp, 0.0f, 1.0f);
  }
  const float ends = kRound / kRamp / 3.0f;
  return (sum / 3.0f - ends) / (1.0f - ends);
}

int Pieces(float length, float piece) {
  return std::max(static_cast<int>(std::ceil(length / piece)), 2);
}

}  // namespace

float Bridge::length() const {
  const float dx = to_x - from_x;
  const float dz = to_z - from_z;
  return std::sqrt(dx * dx + dz * dz);
}

std::pair<float, float> Bridge::At(float along, float across) const {
  const float length = this->length();
  const float dx = (to_x - from_x) / length;
  const float dz = (to_z - from_z) / length;
  return {from_x + dx * along - dz * across, from_z + dz * along + dx * across};
}

std::pair<float, float> Bridge::Along(float x, float z) const {
  const float length = this->length();
  const float dx = (to_x - from_x) / length;
  const float dz = (to_z - from_z) / length;
  return {(x - from_x) * dx + (z - from_z) * dz,
          (z - from_z) * dx - (x - from_x) * dz};
}

std::vector<float> Bridge::Profile() const {
  const int pieces = Pieces(length(), kPiece);
  std::vector<float> heights;
  for (int k = 0; k <= pieces; ++k) {
    const float t = static_cast<float>(k) / static_cast<float>(pieces);
    heights.push_back(from_height + (to_height - from_height) * t + kPlank +
                      rise * std::max(Shape(style, t), 0.0f));
  }
  return heights;
}

float Bridge::Height(float along) const {
  const std::vector<float> heights = Profile();
  const std::size_t last = heights.size() - 1;
  const float at =
      std::clamp(along / length(), 0.0f, 1.0f) * static_cast<float>(last);
  const std::size_t k = std::min(static_cast<std::size_t>(at), last - 1);
  return heights[k] +
         (heights[k + 1] - heights[k]) * (at - static_cast<float>(k));
}

float Bridge::Steepest() const {
  const int pieces = Pieces(length(), kPiece);
  float most = 0.0f;
  for (int k = 0; k < pieces; ++k) {
    const auto at = [&](int i) {
      return Shape(style, static_cast<float>(i) / static_cast<float>(pieces));
    };
    most = std::max(most, std::abs(at(k + 1) - at(k)));
  }
  return most * rise * static_cast<float>(pieces) / length();
}

float Bridge::Away(float x, float z, float before) const {
  const auto [along, across] = Along(x, z);
  const float out =
      std::max({-before - along, along - length() - before, 0.0f});
  const float aside = std::max(std::abs(across) - width / 2.0f, 0.0f);
  return std::sqrt(out * out + aside * aside);
}

std::vector<float> PilesOf(const Bridge& bridge, const GroundHeight& ground) {
  std::vector<float> piles;
  const float length = bridge.length();
  const int spans = Pieces(length, kPilesApart);
  for (int k = 1; k < spans; ++k) {
    const float along =
        length * static_cast<float>(k) / static_cast<float>(spans);
    const auto [x, z] = bridge.At(along, 0.0f);
    if (bridge.Height(along) - ground(x, z) >= kLeastPile) {
      piles.push_back(along);
    }
  }
  return piles;
}

StoreyPlan PlanOf(const Bridge& bridge, const GroundHeight& ground) {
  StoreyPlan plan;
  const float length = bridge.length();
  const float half = bridge.width / 2.0f + kPastRail;
  const auto at = [&](float along, float across) {
    const auto [x, z] = bridge.At(along, across);
    return std::array<float, 2>{x, z};
  };
  const auto outline = [&](float first, float last) {
    return std::vector<std::array<float, 2>>{at(first, -half), at(last, -half),
                                             at(last, half), at(first, half)};
  };
  const auto low = [&](float along) {
    for (const float across : {-half, 0.0f, half}) {
      const auto [x, z] = bridge.At(along, across);
      if (bridge.Height(along) - ground(x, z) < kHeadroom) {
        return true;
      }
    }
    return false;
  };
  // Closes the ground from each end, or under the whole of a low deck.
  float first = 0.0f;
  while (first < length && low(first)) {
    first += kPiece / 2.0f;
  }
  float last = length;
  while (last > first && low(last)) {
    last -= kPiece / 2.0f;
  }
  if (first >= last) {
    plan.floors.push_back(
        {.hole = true, .spans = true, .outline = outline(0.0f, length)});
  } else {
    plan.floors.push_back(
        {.hole = true, .spans = true, .outline = outline(0.0f, first)});
    plan.floors.push_back(
        {.hole = true, .spans = true, .outline = outline(last, length)});
  }
  plan.floors.push_back({.storey = Bridge::kStorey,
                         .x0 = bridge.from_x,
                         .z0 = bridge.from_z,
                         .x1 = bridge.to_x,
                         .z1 = bridge.to_z,
                         .rise = Floor::Rise::kAlong,
                         .outline = outline(0.0f, length),
                         .profile = bridge.Profile()});
  const std::array<float, 2> way = {(bridge.to_x - bridge.from_x) / length,
                                    (bridge.to_z - bridge.from_z) / length};
  const int pieces = Pieces(length, kRailPiece);
  for (int k = 0; k < pieces; ++k) {
    const float from =
        length * static_cast<float>(k) / static_cast<float>(pieces);
    const float to =
        length * static_cast<float>(k + 1) / static_cast<float>(pieces);
    const float a = bridge.Height(from);
    const float b = bridge.Height(to);
    for (const float side : {-1.0f, 1.0f}) {
      const auto [x, z] = at((from + to) / 2.0f, side * bridge.width / 2.0f);
      plan.solids.push_back({.x = x,
                             .z = z,
                             .half_x = (to - from) / 2.0f,
                             .half_z = kRailHalf,
                             .low = std::min(a, b),
                             .high = std::max(a, b) + Bridge::kRail,
                             .open = true,
                             .along = way});
    }
  }
  for (const float along : bridge.piles) {
    for (const float side : {-1.0f, 1.0f}) {
      const auto [x, z] = at(along, side * bridge.width / 2.0f);
      plan.solids.push_back({.round = true,
                             .x = x,
                             .z = z,
                             .outer = Bridge::kPile,
                             .low = ground(x, z) - 1.0f,
                             .high = bridge.Height(along) - 0.2f,
                             .open = true});
    }
  }
  plan.ways_in = {at(-Bridge::kApproach, 0.0f),
                  at(length + Bridge::kApproach, 0.0f)};
  return plan;
}

}  // namespace nanommo
