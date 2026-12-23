#include "server/world/walking.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace nanommo {

namespace {

constexpr float kBody = 0.4f;

// Bisection steps, for a precision of 1.4 mm on a 0.35 m step.
constexpr int kHalvings = 8;

// Meters.
constexpr float kShortStep = 0.25f;

void Step(const Terrain& terrain, Position& at, Coordinate to_x,
          Coordinate to_z, const Built* built, float deepest) {
  const auto lands = [&terrain, built, deepest](
                         Position from, Coordinate x,
                         Coordinate z) -> std::optional<int> {
    if (built != nullptr && Blocks(*built, x.metres(), z.metres())) {
      return std::nullopt;
    }
    return terrain.Step(from, x, z, deepest);
  };
  // The bed lifts a diver.
  const auto put = [&terrain, &at](Coordinate x, Coordinate z, int storey) {
    at = terrain.Clamped(
        {.x = x, .z = z, .storey = storey, .height = at.height});
  };
  // Bisects to the point of contact. Stopping short would let the client's
  // shorter prediction steps diverge.
  const auto reach = [&lands, &put, &at](Coordinate want_x, Coordinate want_z) {
    const Position from = at;
    const float dx = want_x - from.x;
    const float dz = want_z - from.z;
    float open_part = 0.0f;
    float shut_part = 1.0f;
    for (int halving = 0; halving < kHalvings; ++halving) {
      const float middle = (open_part + shut_part) / 2.0f;
      const Coordinate x = from.x + dx * middle;
      const Coordinate z = from.z + dz * middle;
      if (const std::optional<int> storey = lands(from, x, z)) {
        open_part = middle;
        put(x, z, *storey);
      } else {
        shut_part = middle;
      }
    }
  };
  if (const std::optional<int> both = lands(at, to_x, to_z)) {
    put(to_x, to_z, *both);
  } else if (const std::optional<int> along_x = lands(at, to_x, at.z)) {
    // Slide along x, then advance along z up to the obstacle.
    put(to_x, at.z, *along_x);
    reach(to_x, to_z);
  } else if (const std::optional<int> along_z = lands(at, at.x, to_z)) {
    put(at.x, to_z, *along_z);
    reach(to_x, to_z);
  } else {
    reach(to_x, to_z);
  }
}

// Share of the fastest swim along one axis, toward the middle of the land.
float CurrentAt(const Terrain& terrain, Coordinate at) {
  const SwimRules& liquid = terrain.shape().liquid;
  const float inside = terrain.edge() - std::abs(at.metres());
  if (inside >= liquid.current_from) {
    return 0.0f;
  }
  const float share =
      liquid.current * (1.0f - std::max(inside, 0.0f) / liquid.current_from);
  return at.metres() > 0.0f ? -share : share;
}

}  // namespace

bool Blocks(const Built& built, float x, float z) {
  for (const Wall& wall : built.walls) {
    const float dx = wall.to.x - wall.from.x;
    const float dz = wall.to.z - wall.from.z;
    const float length = dx * dx + dz * dz;
    const float along =
        length > 0.0f
            ? ((x - wall.from.x) * dx + (z - wall.from.z) * dz) / length
            : 0.0f;
    const float at = std::clamp(along, 0.0f, 1.0f);
    if (std::hypot(x - wall.from.x - at * dx, z - wall.from.z - at * dz) <
        wall.thickness / 2.0f + kBody) {
      return true;
    }
  }
  for (const Column& column : built.columns) {
    if (std::hypot(x - column.at.x, z - column.at.z) < column.radius + kBody) {
      return true;
    }
  }
  return false;
}

Coordinate InsideEdge(const Terrain& terrain, Coordinate coordinate) {
  return std::clamp(coordinate, Coordinate(-terrain.edge()),
                    Coordinate(terrain.edge()));
}

void Walk(const Terrain& terrain, Position& at, Coordinate to_x,
          Coordinate to_z, const Built* built, float deepest) {
  if (terrain.storeys() == nullptr ||
      !terrain.storeys()->Near(at.x.metres(), at.z.metres(), to_x.metres(),
                               to_z.metres(), 0.0f)) {
    Step(terrain, at, to_x, to_z, built, deepest);
    return;
  }
  // Substeps, since a long one rises too far on stairs and tunnels through
  // rails.
  const float dx = to_x - at.x;
  const float dz = to_z - at.z;
  const int steps = std::max(
      static_cast<int>(std::ceil(std::sqrt(dx * dx + dz * dz) / kShortStep)),
      1);
  const Position start = at;
  Position last = start;
  for (int step = 1; step <= steps; ++step) {
    const float share = static_cast<float>(step) / static_cast<float>(steps);
    const Position next{.x = step == steps ? to_x : start.x + dx * share,
                        .z = step == steps ? to_z : start.z + dz * share};
    Step(terrain, at, at.x + (next.x - last.x), at.z + (next.z - last.z), built,
         deepest);
    last = next;
  }
}

void WalkAlong(const Terrain& terrain, Position& at, float direction_x,
               float direction_z, bool run, float seconds, const Built* built,
               const Pace& pace, float rise) {
  // Here too, since the client's prediction passes raw key directions.
  const float length = std::hypot(direction_x, direction_z);
  if (length > 1.0f) {
    direction_x /= length;
    direction_z /= length;
  }
  const SwimRules& liquid = terrain.shape().liquid;
  float speed = run ? pace.run : pace.walk;
  float current_x = 0.0f;
  float current_z = 0.0f;
  if (const float depth = terrain.Depth(at);
      depth > 0.0f && liquid.floats > 0.0f) {
    speed *=
        1.0f - (1.0f - liquid.pace) * std::min(depth / liquid.floats, 1.0f);
    if (terrain.Swims(at)) {
      const float fastest = pace.run * liquid.pace;
      current_x = fastest * CurrentAt(terrain, at.x);
      current_z = fastest * CurrentAt(terrain, at.z);
    }
  }
  Walk(terrain, at,
       InsideEdge(terrain, at.x + (direction_x * speed + current_x) * seconds),
       InsideEdge(terrain, at.z + (direction_z * speed + current_z) * seconds),
       built);
  if (terrain.Swims(at)) {
    const float wish = std::clamp(rise, -1.0f, 1.0f);
    at.height += (liquid.buoyancy * (1.0f - std::abs(wish)) +
                  wish * (wish > 0.0f ? liquid.rise : liquid.dive)) *
                 seconds;
    at = terrain.Clamped(at);
  }
}

void RoundOff(const Terrain& terrain, Position& at, const Built* built) {
  at.height = Coordinate::FromCentimetres(at.height.centimetres());
  if (terrain.storeys() == nullptr ||
      !terrain.storeys()->Near(at.x.metres(), at.z.metres(), at.x.metres(),
                               at.z.metres(), kRounded)) {
    return;
  }
  // Centimeters, enough to back out of a corner.
  constexpr int32_t kFar = 3;
  const Position from = at;
  std::optional<Position> nearest;
  float least = 0.0f;
  const auto consider = [&](int32_t across, int32_t down) {
    Position next{
        .x = Coordinate::FromCentimetres(from.x.centimetres() + across),
        .z = Coordinate::FromCentimetres(from.z.centimetres() + down),
        .height = from.height};
    const float dx = next.x - from.x;
    const float dz = next.z - from.z;
    const float apart = dx * dx + dz * dz;
    if ((nearest && apart >= least) ||
        (built != nullptr &&
         Blocks(*built, next.x.metres(), next.z.metres()))) {
      return;
    }
    if (const std::optional<int> storey =
            terrain.Step(from, next.x, next.z, Terrain::kAnyDepth)) {
      next.storey = *storey;
      nearest = next;
      least = apart;
    }
  };
  consider(0, 0);
  if (!nearest) {
    // The rounded position is inside a wall, so search around it.
    for (int32_t down = -kFar; down <= kFar; ++down) {
      for (int32_t across = -kFar; across <= kFar; ++across) {
        consider(across, down);
      }
    }
  }
  at = nearest.value_or(from);
}

void Prowl(const Terrain& terrain, Position& at, Coordinate to_x,
           Coordinate to_z, float deepest) {
  if (terrain.Guarded(to_x.metres(), to_z.metres()) &&
      !terrain.Guarded(at.x.metres(), at.z.metres())) {
    return;
  }
  Walk(terrain, at, to_x, to_z, nullptr, deepest);
}

}  // namespace nanommo
