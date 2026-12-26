#include "common/terrain/tiles.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "absl/log/check.h"

#include "common/terrain/noise.h"
#include "common/terrain/terrain.h"

namespace nanommo {

namespace {

// Added to the world seed. Distinct from those of the lands' ground.
constexpr uint32_t kShores = 6101;
constexpr uint32_t kInlets = 6102;
constexpr uint32_t kTops = 6103;
constexpr uint32_t kBends = 6201;
constexpr uint32_t kSpurs = 6202;
constexpr uint32_t kCrests = 6203;
constexpr uint32_t kStacks = 6204;

// Meters from a seam over which its height gives way to that of the land.
constexpr float kSewn = 32.0f;

// Meters over which the crease between a neck and a land is rounded, up from 0
// at the sea floor.
constexpr float kCrease = 3.0f;
constexpr float kCreaseRises = 6.0f;

// Meters from the shore of a neck to its top, and down to the sea floor.
constexpr float kNeckRises = 24.0f;
constexpr float kNeckFalls = 36.0f;

// Noise amplitudes. The shore is a share of half the width, the top one of the
// height.
constexpr float kShoreNoise = 0.3f;
constexpr float kInletNoise = 2.5f;
constexpr float kTopNoise = 0.45f;

// Meters from the foot of a dyke to its crest, and down to the sea floor.
constexpr float kDykeRises = 6.0f;
constexpr float kDykeFalls = 16.0f;
constexpr float kBendNoise = 20.0f;
constexpr float kSpurNoise = 22.0f;

// Rocks beside a dyke, up to this many meters from it, where the noise is
// higher. Meters from their foot to where it's higher by 1.
constexpr float kStacksOut = 22.0f;
constexpr float kStackNoise = 0.4f;
constexpr float kStackSize = 24.0f;

// Half width of the rock along the seam that no noise cuts through, in meters,
// and the share of the spurs' noise that it has on top.
constexpr float kCore = 4.0f;
constexpr float kCoreNoise = 0.5f;
constexpr float kSlits = 12.0f;

// Meters over which the rock comes up beside the gap for the road, and the
// share of the spurs' noise that its sides have.
constexpr float kGapRises = 8.0f;
constexpr float kGapNoise = 0.6f;

// Meters above the ground from which a dyke stands in the way, and past its
// foot.
constexpr float kTooSteep = 0.8f;
constexpr float kFoot = 1.0f;

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

// Steep at 0 and level at 1.
float Bow(float t) {
  const float clamped = std::min(t, 1.0f);
  return clamped * (2.0f - clamped);
}

// The higher of the two, with the crease between them rounded over `round`
// meters.
float SmoothMax(float a, float b, float round) {
  const float higher = std::max(a, b);
  const float near = round - std::abs(a - b);
  return near > 0.0f ? higher + near * near / (4.0f * round) : higher;
}

float NeckHeight(uint32_t world_seed, const Seam& seam, Place at, float off) {
  const Neck& neck = seam.neck;
  const auto [x, z] = at;
  if (off > neck.width + kNeckFalls) {
    return seam.sea_floor;
  }
  const float shore =
      0.5f * neck.width *
          (1.0f + kShoreNoise *
                      Fractal(world_seed + kShores, x / 52.0f, z / 52.0f, 3)) +
      kInletNoise * Fractal(world_seed + kInlets, x / 13.0f, z / 13.0f, 2);
  const float inside = shore - off;
  if (inside < 0.0f) {
    return seam.sea_floor * Bow(-inside / kNeckFalls);
  }
  const float top =
      neck.height *
      (1.0f + kTopNoise * Fractal(world_seed + kTops, x / 34.0f, z / 34.0f, 3));
  return top * Bow(inside / kNeckRises);
}

bool NearDyke(const Seam& seam, float z) {
  return seam.dyke.width > 0.0f &&
         std::abs(z - seam.z) < 0.5f * seam.dyke.width + kBendNoise +
                                    std::max(kSpurNoise, kStacksOut) +
                                    kDykeFalls;
}

struct Wall {
  // Meters from its foot at sea level, negative on the rock.
  float out = std::numeric_limits<float>::infinity();
  // Above the neck, 0 where there's none.
  float rise = 0.0f;
};

// `off` is the distance to the road, and `neck` the height of the neck.
Wall WallAt(uint32_t world_seed, const Seam& seam, Place at, float off,
            float neck) {
  const Dyke& dyke = seam.dyke;
  const auto [x, z] = at;
  Wall wall;
  if (!NearDyke(seam, z)) {
    return wall;
  }
  const float bend =
      kBendNoise * Noise(world_seed + kBends, x / 80.0f, seam.z / 80.0f);
  const float spurs =
      kSpurNoise * Fractal(world_seed + kSpurs, x / 26.0f, z / 26.0f, 4);
  const float from_seam = std::abs(z - seam.z);
  const float from_middle = std::abs(z - seam.z - bend);
  const float stacks = Fractal(world_seed + kStacks, x / 14.0f, z / 14.0f, 2);
  const float from_side = from_middle - 0.5f * dyke.width;
  // Rounded, which fills the slits between the two.
  const float rock =
      SmoothMax(spurs - from_side,
                kCore + kCoreNoise * std::abs(spurs) - from_seam, kSlits);
  wall.out = std::min(-rock, std::max(kStackSize * (kStackNoise - stacks),
                                      from_side - kStacksOut));
  const float closed =
      Smooth((off - 0.5f * dyke.gap - kGapNoise * std::abs(spurs)) / kGapRises);
  if (wall.out >= 0.0f) {
    wall.rise = std::max(
        closed * (seam.sea_floor * Bow(wall.out / kDykeFalls) - neck), 0.0f);
    return wall;
  }
  const float crest =
      dyke.lowest +
      (dyke.highest - dyke.lowest) *
          std::clamp(0.5f + 0.9f * Fractal(world_seed + kCrests, x / 19.0f,
                                           z / 19.0f, 3),
                     0.0f, 1.0f);
  wall.rise =
      closed * (crest * Bow(-wall.out / kDykeRises) - std::min(neck, 0.0f));
  return wall;
}

float FromLine(const std::vector<Place>& line, Place at) {
  return FromRoute(line, at.x, at.z).first;
}

// Whether the neck and the dyke of a seam can reach there.
bool Reaches(const Seam& seam, float z) {
  const std::vector<Place>& line = seam.neck.line;
  const float beside = seam.neck.width + kNeckFalls;
  return (z > line.front().z - beside && z < line.back().z + beside) ||
         NearDyke(seam, z);
}

}  // namespace

std::array<LandShare, 2> BlendAt(std::span<const Tile> tiles, Place at) {
  CHECK(!tiles.empty()) << "BlendAt() needs a tile";
  constexpr float kHalf = kTileSize / 2.0f;
  std::size_t own = 0;
  while (own + 1 < tiles.size() && at.z >= tiles[own + 1].middle.z - kHalf) {
    ++own;
  }
  const float south = at.z - tiles[own].middle.z;
  const std::size_t next = south < 0.0f ? own - 1 : own + 1;
  // Wraps around at the northern end of the row.
  if (next >= tiles.size()) {
    return {{{.land = tiles[own].land, .share = 1.0f},
             {.land = tiles[own].land, .share = 0.0f}}};
  }
  const float inside = kHalf - std::abs(south);
  const float share = Smooth(0.5f + inside / kBlendBand);
  return {{{.land = tiles[own].land, .share = share},
           {.land = tiles[next].land, .share = 1.0f - share}}};
}

float SeamHeight(uint32_t world_seed, const Seam& seam, Place at) {
  const float off = FromLine(seam.neck.line, at);
  const float neck = NeckHeight(world_seed, seam, at, off);
  return neck + WallAt(world_seed, seam, at, off, neck).rise;
}

float JoinedHeight(uint32_t seed, const TileJoin& join, LocalPlace at,
                   float land) {
  const Place place{.x = join.middle.x + at.x, .z = join.middle.z + at.z};
  for (const Seam& seam : join.seams) {
    if (!Reaches(seam, place.z)) {
      continue;
    }
    const float shared = SeamHeight(seed - join.land_seed, seam, place);
    const float round =
        kCrease * Smooth((shared - seam.sea_floor) / kCreaseRises);
    const float raised = SmoothMax(land, shared, round);
    const float out = std::abs(place.z - seam.z) / kSewn;
    // At 1, the sum would round it.
    land = out < 1.0f ? shared + (raised - shared) * Smooth(out) : raised;
  }
  return land;
}

float DykeTop(uint32_t seed, const TileJoin& join, Place at) {
  float top = -std::numeric_limits<float>::infinity();
  for (const Seam& seam : join.seams) {
    if (!NearDyke(seam, at.z)) {
      continue;
    }
    const uint32_t world_seed = seed - join.land_seed;
    const float off = FromLine(seam.neck.line, at);
    const float neck = NeckHeight(world_seed, seam, at, off);
    const Wall wall = WallAt(world_seed, seam, at, off, neck);
    if (wall.out < kFoot && wall.rise > kTooSteep) {
      top = std::max(top, neck + wall.rise);
    }
  }
  return top;
}

float FromJoinRoads(const TileJoin& join, Place at) {
  float closest = std::numeric_limits<float>::infinity();
  for (const NeckRoad& road : join.roads) {
    closest = std::min(closest, FromLine(road.through, at) - road.half);
  }
  return closest;
}

}  // namespace nanommo
