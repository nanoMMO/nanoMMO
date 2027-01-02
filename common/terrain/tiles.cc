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

#include "common/terrain/dunes.h"
#include "common/terrain/groves.h"
#include "common/terrain/noise.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"

namespace nanommo {

namespace {

// Added to the world seed. Distinct from those of the lands' ground.
constexpr uint32_t kShores = 6101;
constexpr uint32_t kInlets = 6102;
constexpr uint32_t kTops = 6103;
constexpr uint32_t kGroups = 6201;
constexpr uint32_t kSpurs = 6202;
constexpr uint32_t kCrests = 6203;
constexpr uint32_t kStacks = 6204;
constexpr uint32_t kNorthSide = 6205;
constexpr uint32_t kSouthSide = 6206;
constexpr uint32_t kRough = 6207;
// Added to the seed of a land.
constexpr uint32_t kWoods = 2000;

// Meters from a seam over which the height gives way to that of the land.
constexpr float kSewn = 32.0f;

// Meters over which the crease between a neck and a land is rounded, up from 0
// at the sea floor.
constexpr float kCrease = 3.0f;
constexpr float kCreaseRises = 6.0f;

// Meters from the shore of a neck to the top, and down to the sea floor.
constexpr float kNeckRises = 24.0f;
constexpr float kNeckFalls = 36.0f;

// Noise amplitudes. The shore is a share of half the width, the top one of the
// height.
constexpr float kShoreNoise = 0.3f;
constexpr float kInletNoise = 2.5f;
constexpr float kTopNoise = 0.45f;

// Share of a land's hills that a neck has, and the lowest that the top gets.
constexpr float kNeckHills = 0.5f;
constexpr float kLowestTop = 1.7f;
// Meters from the road over which the hills and dunes of a neck come up to
// their height, and the share of it that the road goes over.
constexpr float kFromRoad = 18.0f;
constexpr float kOnTheRoad = 0.3f;

// Meters from the way through a dyke to where it has full size.
constexpr float kDykeGrows = 120.0f;
// Meters along a dyke from one group of high rocks to the next, and between
// the places where it goes far to the north or to the south, with how far.
constexpr float kGroup = 43.0f;
constexpr float kNorthBend = 34.0f;
constexpr float kSouthBend = 29.0f;
constexpr float kNorthReach = 20.0f;
constexpr float kSouthReach = 30.0f;
// Meters from the foot of a dyke to the crest and for each meter of height,
// and down to the sea floor.
constexpr float kDykeRises = 2.5f;
constexpr float kDykeLeans = 0.8f;
constexpr float kDykeFalls = 16.0f;
constexpr float kSpurNoise = 13.0f;
// Steps in the rock and the share of them in the height.
constexpr float kStep = 2.1f;
constexpr float kStepped = 0.6f;

// Rocks beside a dyke, up to this many meters from it, where the noise is
// higher than a limit that rises on the way out. Meters from their foot to
// where the noise is higher by 1.
constexpr float kStacksOut = 42.0f;
constexpr float kStackNoise = 0.2f;
constexpr float kFewerStacks = 0.5f;
constexpr float kStackSize = 20.0f;

// Half width of the rock along the seam that no noise cuts through, in meters,
// and the share of the spurs' noise that it has on top.
constexpr float kCore = 4.0f;
constexpr float kCoreNoise = 0.5f;
constexpr float kSlits = 8.0f;

// Meters over which the rock comes up beside the gap for the road, and the
// share of the spurs' noise that the sides have.
constexpr float kGapRises = 9.0f;
constexpr float kGapNoise = 0.6f;

// Meters above the ground from which a dyke stands in the way, and past the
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

// The hills and dunes of a land.
float ReliefHeight(uint32_t world_seed, const NeckRelief& relief, Place at) {
  const LocalPlace own{.x = at.x - relief.middle.x,
                       .z = at.z - relief.middle.z};
  const uint32_t seed = world_seed + relief.land_seed;
  float height =
      kNeckHills * relief.hills *
      Fractal(seed, own.x / relief.hill_scale, own.z / relief.hill_scale, 5);
  if (relief.dunes.height > 0.0f) {
    height += DuneHeight(seed, relief.dunes, own);
  }
  return height;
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
  const float plain =
      neck.height *
      (1.0f + kTopNoise * Fractal(world_seed + kTops, x / 34.0f, z / 34.0f, 3));
  const float south = SouthShare(seam.z, z);
  const float relief =
      (1.0f - south) * ReliefHeight(world_seed, seam.north, at) +
      south * ReliefHeight(world_seed, seam.south, at);
  const float over = kOnTheRoad + (1.0f - kOnTheRoad) * Smooth(off / kFromRoad);
  const float top = std::max(plain + over * relief, kLowestTop);
  return top * Bow(inside / kNeckRises);
}

bool NearDyke(const Seam& seam, float z) {
  return seam.dyke.width > 0.0f &&
         std::abs(z - seam.z) <
             0.5f * seam.dyke.width + std::max(kNorthReach, kSouthReach) +
                 std::max(kSpurNoise, kStacksOut) + kDykeFalls;
}

struct Wall {
  // Meters from the foot at sea level, negative on the rock.
  float out = std::numeric_limits<float>::infinity();
  // Above the neck, 0 where there's none.
  float rise = 0.0f;
};

// `off` is the distance to the road, and `neck` the height of the neck.
//
//   north   . stack    ____                 .
//             ______--'      '--.____    __          way through
//   seam     |__core_____________________|      off = 0 at the road
//               '--._______.-'     '----'
//   south        group         saddle        .
//
Wall WallAt(uint32_t world_seed, const Seam& seam, Place at, float off,
            float neck) {
  const Dyke& dyke = seam.dyke;
  const auto [x, z] = at;
  Wall wall;
  if (!NearDyke(seam, z)) {
    return wall;
  }
  // From 0 to 1, the same across the whole dyke.
  const auto along = [&](uint32_t noise, float across) {
    return Smooth(
        0.5f + 1.25f * Noise(world_seed + noise, x / across, seam.z / across));
  };
  const float grown = Smooth((off - 0.5f * dyke.gap) / kDykeGrows);
  const float spurs =
      kSpurNoise * Fractal(world_seed + kSpurs, x / 24.0f, z / 24.0f, 4);
  const float from_seam = z - seam.z;
  const float reach = from_seam < 0.0f
                          ? kNorthReach * along(kNorthSide, kNorthBend)
                          : kSouthReach * along(kSouthSide, kSouthBend);
  const float half = 0.5f * dyke.width + (0.15f + 0.85f * grown) * reach;
  const float from_side = std::abs(from_seam) - half;
  // Rounded, which fills the slits between the two.
  const float rock = SmoothMax(
      spurs - from_side,
      kCore + kCoreNoise * std::abs(spurs) - std::abs(from_seam), kSlits);
  const float stacks = Fractal(world_seed + kStacks, x / 13.0f, z / 13.0f, 2);
  const float away = std::max(from_side, 0.0f) / kStacksOut;
  const float stack =
      away < 1.0f ? kStackSize * (stacks - kStackNoise - kFewerStacks * away)
                  : -std::numeric_limits<float>::infinity();
  wall.out = -std::max(rock, stack);
  const float closed =
      Smooth((off - 0.5f * dyke.gap - kGapNoise * std::abs(spurs)) / kGapRises);
  if (wall.out >= 0.0f) {
    wall.rise = std::max(
        closed * (seam.sea_floor * Bow(wall.out / kDykeFalls) - neck), 0.0f);
    return wall;
  }
  const float peaks = Smooth(
      0.5f + 1.2f * Fractal(world_seed + kCrests, x / 30.0f, z / 30.0f, 3));
  const float rough =
      1.4f * Fractal(world_seed + kRough, x / 7.0f, z / 7.0f, 2);
  const float tall = (0.25f + 0.75f * grown) *
                     (0.12f + 0.88f * along(kGroups, kGroup)) * peaks *
                     (1.0f - 0.6f * std::min(away, 1.0f));
  const float crest = std::max(
      dyke.lowest + (dyke.highest - dyke.lowest) * tall + rough, dyke.lowest);
  const float up = crest * Bow(-wall.out / (kDykeRises + kDykeLeans * crest));
  const float step = std::floor(up / kStep);
  const float stepped =
      kStep * (step + Smooth((up / kStep - step - 0.5f) / 0.5f));
  wall.rise = closed * (std::max(up + kStepped * (stepped - up),
                                 std::min(up, dyke.lowest)) -
                        std::min(neck, 0.0f));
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

float SouthShare(float seam, float z) {
  return Smooth(0.5f + (z - seam) / kBlendBand);
}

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

float WoodsNoise(uint32_t seed, LocalPlace at) {
  return Fractal(seed + kWoods, at.x / 60.0f, at.z / 60.0f, 3);
}

float JoinedWoods(uint32_t seed, const TileJoin& join, Place at) {
  const Seam& seam = *std::ranges::min_element(
      join.seams, {},
      [at](const Seam& each) { return std::abs(each.z - at.z); });
  const auto noise = [&](const NeckRelief& relief) {
    return WoodsNoise(
        seed - join.land_seed + relief.land_seed,
        {.x = at.x - relief.middle.x, .z = at.z - relief.middle.z});
  };
  const float south = SouthShare(seam.z, at.z);
  return (1.0f - south) * noise(seam.north) + south * noise(seam.south);
}

float FromDyke(uint32_t seed, const TileJoin& join, Place at) {
  float closest = std::numeric_limits<float>::infinity();
  for (const Seam& seam : join.seams) {
    if (NearDyke(seam, at.z)) {
      const uint32_t world_seed = seed - join.land_seed;
      const float off = FromLine(seam.neck.line, at);
      const float neck = NeckHeight(world_seed, seam, at, off);
      closest = std::min(closest, WallAt(world_seed, seam, at, off, neck).out);
    }
  }
  return closest;
}

float FromJoinRoads(const TileJoin& join, Place at) {
  float closest = std::numeric_limits<float>::infinity();
  for (const NeckRoad& road : join.roads) {
    closest = std::min(closest, FromLine(road.through, at) - road.half);
  }
  return closest;
}

}  // namespace nanommo
