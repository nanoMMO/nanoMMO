#include "common/terrain/storey_paths.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numbers>
#include <optional>
#include <queue>
#include <utility>
#include <vector>

#include "common/terrain/storeys.h"

namespace nanommo {

namespace {

constexpr float kDiagonal = std::numbers::sqrt2_v<float>;

// Sampling distance along a straight line. Meters.
constexpr float kLook = 0.2f;

// Clockwise from east. Even indexes are straight, odd ones diagonal.
constexpr std::array<std::array<int, 2>, 8> kWays = {{
    {1, 0},
    {1, 1},
    {0, 1},
    {-1, 1},
    {-1, 0},
    {-1, -1},
    {0, -1},
    {1, -1},
}};

// Steeper than the stairs, which keeps the estimate admissible.
constexpr float kSteepest = 1.0f;

// Search radius in squares for an open one near the start and the goal.
constexpr int kNear = 2;

}  // namespace

bool StraightWalk(const WorldGround& ground, Position from, Position to) {
  const float dx = to.x - from.x;
  const float dz = to.z - from.z;
  const int points = std::max(
      static_cast<int>(std::ceil(std::sqrt(dx * dx + dz * dz) / kLook)), 1);
  Position at = from;
  for (int point = 1; point <= points; ++point) {
    const float share = static_cast<float>(point) / static_cast<float>(points);
    const Coordinate x = from.x + dx * share;
    const Coordinate z = from.z + dz * share;
    const std::optional<int> storey =
        ground.At(x.metres(), z.metres()).Step(at, x, z);
    if (!storey) {
      return false;
    }
    at = {.x = x, .z = z, .storey = *storey};
  }
  return at.storey == to.storey;
}

StoreyPaths::StoreyPaths(const Terrain& terrain, int index) {
  const Storeys::Site& site = terrain.storeys()->sites()[index];
  bounds_ = site.bounds();
  const bool turned = site.plan().lattice.has_value();
  lattice_ = site.plan().lattice.value_or(Lattice());
  const auto [along_x, along_z] = lattice_.along;
  // The box around `in` along the lattice, out to whole squares.
  const auto around = [&](const Storeys::Bounds& in) {
    constexpr float kFar = std::numeric_limits<float>::max();
    Storeys::Bounds box{kFar, kFar, -kFar, -kFar};
    for (const float x : {in.x0, in.x1}) {
      for (const float z : {in.z0, in.z1}) {
        const float dx = x - lattice_.x;
        const float dz = z - lattice_.z;
        const float across = dx * along_x + dz * along_z;
        const float down = dz * along_x - dx * along_z;
        box = {std::min(box.x0, across), std::min(box.z0, down),
               std::max(box.x1, across), std::max(box.z1, down)};
      }
    }
    const auto edge = [](float at) {
      return (std::floor(at / kSquare + 0.5f) - 0.5f) * kSquare;
    };
    box.x0 = edge(box.x0);
    box.z0 = edge(box.z0);
    return box;
  };
  const auto add = [&](int storey, const Storeys::Bounds& bounds) {
    const Storeys::Bounds in = turned ? around(bounds) : bounds;
    Layer layer{
        .storey = storey,
        .x0 = in.x0,
        .z0 = in.z0,
        .across = static_cast<int>(std::ceil((in.x1 - in.x0) / kSquare)),
        .down = static_cast<int>(std::ceil((in.z1 - in.z0) / kSquare))};
    layer.spots.assign(static_cast<std::size_t>(layer.across) *
                           static_cast<std::size_t>(layer.down),
                       -1);
    for (int j = 0; j < layer.down; ++j) {
      for (int i = 0; i < layer.across; ++i) {
        const float across =
            layer.x0 + (static_cast<float>(i) + 0.5f) * kSquare;
        const float down = layer.z0 + (static_cast<float>(j) + 0.5f) * kSquare;
        const Position at{.x = lattice_.x + across * along_x - down * along_z,
                          .z = lattice_.z + across * along_z + down * along_x,
                          .storey = storey};
        if ((!turned || bounds.Has(at.x.metres(), at.z.metres())) &&
            terrain.Walkable(at)) {
          layer.spots[j * layer.across + i] =
              static_cast<int32_t>(spots_.size());
          spots_.push_back({.at = at, .height = terrain.Height(at)});
        }
      }
    }
    layers_.push_back(std::move(layer));
  };
  if (!site.plan().ways_in.empty()) {
    add(0, bounds_);
  }
  for (const int storey : site.storeys()) {
    if (storey != 0) {
      add(storey, site.BoundsOf(storey));
    }
  }
  steps_.resize(spots_.size());
  const auto step = [&](const Spot& from, int way) -> int32_t {
    const auto& [di, dj] = kWays[way];
    const float across = kSquare * static_cast<float>(di);
    const float down = kSquare * static_cast<float>(dj);
    const float x = from.at.x.metres() + across * along_x - down * along_z;
    const float z = from.at.z.metres() + across * along_z + down * along_x;
    // The neighbor can be a floor up or down at the end of a stair.
    for (const int storey :
         {from.at.storey, from.at.storey + 1, from.at.storey - 1}) {
      const int spot = SpotIn(storey, x, z);
      if (spot >= 0 && StraightWalk(terrain, from.at, spots_[spot].at)) {
        return spot;
      }
    }
    return -1;
  };
  for (std::size_t k = 0; k < spots_.size(); ++k) {
    for (int way = 0; way < 8; way += 2) {
      steps_[k][way] = step(spots_[k], way);
    }
    for (int way = 1; way < 8; way += 2) {
      // A diagonal step needs both adjacent squares open.
      steps_[k][way] = steps_[k][way - 1] >= 0 && steps_[k][(way + 1) % 8] >= 0
                           ? step(spots_[k], way)
                           : -1;
    }
  }
  cost_.resize(spots_.size());
  came_from_.resize(spots_.size());
  stamp_.assign(spots_.size(), 0);
}

int StoreyPaths::SpotIn(int storey, float x, float z) const {
  const float dx = x - lattice_.x;
  const float dz = z - lattice_.z;
  const float across = dx * lattice_.along[0] + dz * lattice_.along[1];
  const float down = dz * lattice_.along[0] - dx * lattice_.along[1];
  for (const Layer& layer : layers_) {
    if (layer.storey != storey) {
      continue;
    }
    // Compare as floats, since a far position doesn't fit in an int.
    const float i = std::floor((across - layer.x0) / kSquare);
    const float j = std::floor((down - layer.z0) / kSquare);
    if (i >= 0.0f && j >= 0.0f && i < static_cast<float>(layer.across) &&
        j < static_cast<float>(layer.down)) {
      return layer
          .spots[static_cast<int>(j) * layer.across + static_cast<int>(i)];
    }
  }
  return -1;
}

int StoreyPaths::SpotNear(const Terrain& terrain, Position at) const {
  int nearest = -1;
  float closest = std::numeric_limits<float>::max();
  for (int dj = -kNear; dj <= kNear; ++dj) {
    for (int di = -kNear; di <= kNear; ++di) {
      const float x = at.x.metres() + static_cast<float>(di) * kSquare;
      const float z = at.z.metres() + static_cast<float>(dj) * kSquare;
      // A stair counts as the storey above, down to the foot.
      for (int storey = at.storey - 1; storey <= at.storey + 1; ++storey) {
        const int spot = SpotIn(storey, x, z);
        if (spot < 0) {
          continue;
        }
        const Position there = spots_[spot].at;
        const float apart_x = there.x - at.x;
        const float apart_z = there.z - at.z;
        const float apart = apart_x * apart_x + apart_z * apart_z;
        if (apart < closest && StraightWalk(terrain, at, there)) {
          nearest = spot;
          closest = apart;
        }
      }
    }
  }
  return nearest;
}

// Octile distance or the climb, whichever is larger.
float StoreyPaths::Estimate(int spot, int goal) const {
  const Spot& from = spots_[spot];
  const Spot& to = spots_[goal];
  const float across = std::abs(to.at.x - from.at.x);
  const float down = std::abs(to.at.z - from.at.z);
  return std::max(
      std::max(across, down) + (kDiagonal - 1.0f) * std::min(across, down),
      std::abs(to.height - from.height) / kSteepest);
}

std::vector<Position> StoreyPaths::Find(const Terrain& terrain, Position from,
                                        Position to) {
  searched_ = 0;
  length_ = 0.0f;
  arrived_ = false;
  if (StraightWalk(terrain, from, to)) {
    arrived_ = true;
    length_ = std::hypot(to.x - from.x, to.z - from.z);
    return {to};
  }
  const int start = SpotNear(terrain, from);
  const int goal = SpotNear(terrain, to);
  if (start < 0 || goal < 0) {
    return {};
  }
  ++search_;
  // No decrease-key. Outdated entries are skipped when popped.
  using Entry = std::pair<float, int>;
  std::priority_queue<Entry, std::vector<Entry>, std::greater<>> frontier;
  stamp_[start] = search_;
  cost_[start] = 0.0f;
  came_from_[start] = -1;
  frontier.push({Estimate(start, goal), start});
  int nearest = start;
  float nearest_left = Estimate(start, goal);
  while (!frontier.empty()) {
    const auto [estimate, spot] = frontier.top();
    frontier.pop();
    const float left = Estimate(spot, goal);
    if (estimate > cost_[spot] + left + 1e-3f) {
      continue;
    }
    ++searched_;
    if (left < nearest_left) {
      nearest = spot;
      nearest_left = left;
    }
    if (spot == goal) {
      arrived_ = true;
      break;
    }
    for (int way = 0; way < 8; ++way) {
      const int next = steps_[spot][way];
      if (next < 0) {
        continue;
      }
      const float cost =
          cost_[spot] + (way % 2 == 0 ? 1.0f : kDiagonal) * kSquare;
      if (stamp_[next] != search_ || cost < cost_[next]) {
        stamp_[next] = search_;
        cost_[next] = cost;
        came_from_[next] = spot;
        frontier.push({cost + Estimate(next, goal), next});
      }
    }
  }
  if (arrived_) {
    nearest = goal;
  }
  length_ = cost_[nearest];
  std::vector<Position> spots;
  for (int spot = nearest; spot >= 0; spot = came_from_[spot]) {
    spots.push_back(spots_[spot].at);
  }
  std::ranges::reverse(spots);
  if (arrived_) {
    spots.push_back(to);
  }
  // String pulling, as in Paths::Straighten().
  std::vector<Position> way;
  Position at = from;
  std::size_t next = 0;
  while (next < spots.size()) {
    std::size_t farthest = next;
    while (farthest + 1 < spots.size() &&
           StraightWalk(terrain, at, spots[farthest + 1])) {
      ++farthest;
    }
    way.push_back(spots[farthest]);
    at = spots[farthest];
    next = farthest + 1;
  }
  return way;
}

}  // namespace nanommo
