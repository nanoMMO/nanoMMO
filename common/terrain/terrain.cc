#include "common/terrain/terrain.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <ranges>
#include <tuple>
#include <utility>
#include <vector>

#include "absl/log/check.h"
#include "absl/log/log.h"

#include "common/terrain/dunes.h"
#include "common/terrain/groves.h"
#include "common/terrain/height_field.h"
#include "common/terrain/noise.h"
#include "common/terrain/sky_islands.h"

namespace nanommo {

namespace {

constexpr int kBoardCells = 6;
constexpr int kIslandCells = 256;
static_assert(kIslandCells * Terrain::kCell == kTileSize);

// Scale above which the trunk gets thicker.
constexpr float kTallest = 1.4f;
constexpr float kRoom = 1.5f;

// Seed offsets, distinct from those of the ground and the trees.
constexpr uint32_t kRockDice = 4321;
constexpr uint32_t kRockFields = 4361;

// Meters above the sea.
constexpr float kDryRock = 0.25f;

// Minimum gap between a trunk and a rock. Meters.
constexpr float kRockRoom = 0.2f;

// Radius of a rock as a fraction of the size. Rocks are irregular.
constexpr float kRockHalf = 0.45f;

// As shares of a rock's size, the distance from the middle at which the ground
// is sampled, and the radius of the flat top.
constexpr float kRockFoot = 0.25f;
constexpr float kRockFlat = 0.3f;

// A top keeps this much above the ground, which tells a body on it from one on
// foot. Meters.
constexpr float kLeastTop = 0.12f;

// Side of the squares that know which canyons are close. Meters.
constexpr float kCanyonSquare = 8.0f;

float LakeAngle(uint32_t seed) {
  return 2.0f * std::numbers::pi_v<float> * Fraction(Hash(seed + 600, 0, 0));
}

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

// Noise sampled on a circle, which makes the edge continuous.
float TownEdgeOf(uint32_t seed, const Town& town, LocalPlace at) {
  const auto [x, z] = at;
  const float from_middle = std::sqrt(x * x + z * z);
  if (town.radius <= 0.0f || from_middle < 1e-3f) {
    return town.radius;
  }
  const float out_x = x / from_middle;
  const float out_z = z / from_middle;
  return town.Side(at) *
         (1.0f + town.bulge * Fractal(seed + 701, 1.3f * out_x + 5.0f,
                                      1.3f * out_z + 5.0f, 2));
}

// Distance to the fjord's center line, and position along it from the head.
std::pair<float, float> FromFjord(uint32_t seed, int fjord, int fjords, float x,
                                  float z) {
  const float turn = Fraction(Hash(seed + 501, 0, 0)) +
                     (static_cast<float>(fjord) +
                      0.3f * Fraction(Hash(seed + 501, fjord, 1))) /
                         static_cast<float>(fjords);
  const float cosine = SineOfTurn(turn + 0.25f);
  const float sine = SineOfTurn(turn);
  const float along = x * cosine + z * sine;
  const float across = -x * sine + z * cosine;
  const float wind = 22.0f * Fractal(seed + 502 + fjord, along / 70.0f,
                                     static_cast<float>(fjord) * 7.3f, 2);
  return {std::abs(across - wind), along - 70.0f};
}

// Meters. Drop of the cliff face, pool bed, pool beach, and stream depth.
constexpr float kFace = 2.5f;
constexpr float kPoolBed = -1.8f;
constexpr float kPoolBeach = 0.4f;
constexpr float kStreamBed = 0.4f;
// Meters. The notch the stream falls through, and the gorge above it.
constexpr float kNotchGap = 2.0f;
constexpr float kNotchWall = 1.0f;
constexpr float kGorge = 5.0f;
constexpr float kGorgeBed = 0.9f;

float FallHeight(const Fall& fall, float x, float z, float land) {
  const auto [out, across] = fall.Out(x, z);
  // The notch moves the cliff and the pool back by kNotch.
  const float notched =
      1.0f -
      Smooth((std::abs(across) - fall.width / 2.0f - kNotchGap) / kNotchWall);
  const float shifted = out + Fall::kNotch * notched;
  const float spread = 1.5f * fall.height;
  const float behind = std::max(-fall.back() - out, 0.0f);
  const float off = std::max(std::abs(across) - fall.side(), 0.0f);
  const float ahead = std::max(shifted, 0.0f) * spread / kFace;
  const float away =
      std::sqrt(behind * behind + off * off + ahead * ahead) / spread;
  if (away < 1.0f) {
    land = std::max(land, fall.height * (1.0f - Smooth(away)));
  }
  const float lip = out + Fall::kNotch;
  const float banks = Smooth((std::abs(across) - fall.width / 2.0f) / 1.5f);
  if (lip < 0.0f && out > -fall.back() && banks < 1.0f) {
    const float bed =
        kStreamBed + (kGorgeBed - kStreamBed) * Smooth((lip + kGorge) / kGorge);
    land = std::min(land, fall.height - bed * (1.0f - banks));
  }
  // Pool as a bowl, deepest in front of the cliff's foot.
  const float reach = fall.pool / 2.0f;
  const float deepest = out - 0.35f * fall.pool;
  const float from = std::hypot(
      deepest < 0.0f ? std::min(deepest + Fall::kNotch * notched, 0.0f)
                     : deepest,
      across);
  const float carved = 1.0f - Smooth((from - reach - 22.0f) / 10.0f);
  if (shifted >= 0.0f && carved > 0.0f) {
    const float bowl = kPoolBed +
                       (kPoolBeach - kPoolBed) * Smooth((from - 0.3f * reach) /
                                                        (0.7f * reach + 2.0f)) +
                       0.5f * std::max(from - reach - 2.0f, 0.0f);
    land -= carved * std::max(land - bowl, 0.0f);
  }
  return land;
}

bool InFallsWay(const IslandShape& shape, float x, float z) {
  return std::ranges::any_of(shape.falls, [x, z](const Fall& fall) {
    const auto [out, across] = fall.Out(x, z);
    return (out > -fall.back() - 2.0f && out < fall.pool + 2.0f &&
            std::abs(across) < fall.width / 2.0f + 3.0f) ||
           (out > -3.0f && out < 2.0f && std::abs(across) < fall.side() + 2.0f);
  });
}

// Signed distance to the crag's edge, negative on top.
float OutOfCrag(uint32_t seed, const Crag& crag, LocalPlace at) {
  const auto [x, z] = at;
  const float across =
      std::max(std::abs(x - crag.x) - crag.half_x + crag.corner, 0.0f);
  const float down =
      std::max(std::abs(z - crag.z) - crag.half_z + crag.corner, 0.0f);
  const float out = std::sqrt(across * across + down * down) - crag.corner;
  const float noise = Fractal(seed + 5200, x / 22.0f, z / 22.0f, 3);
  return out - crag.ragged * std::clamp(0.5f + 0.9f * noise, 0.0f, 1.0f);
}

// Two steep sections with a ledge between, placed by noise.
float CragHeight(uint32_t seed, const Crag& crag, float x, float z,
                 float land) {
  const float out = OutOfCrag(seed, crag, {.x = x, .z = z});
  if (out <= 0.0f) {
    return crag.top;
  }
  if (out < crag.cliff) {
    const float down = out / crag.cliff;
    const float ledge = std::clamp(
        0.45f + 0.5f * Noise(seed + 5210, x / 14.0f, z / 14.0f), 0.2f, 0.7f);
    const float share = 0.55f * Smooth(down / ledge) +
                        0.45f * Smooth((down - ledge) / (1.0f - ledge));
    const float crumbs = 1.6f * Fractal(seed + 5220, x / 5.0f, z / 5.0f, 2) *
                         Smooth(4.0f * down) * Smooth(4.0f - 4.0f * down);
    return crag.top + (crag.bed - crag.top) * share + crumbs;
  }
  const float shore = Smooth((out - crag.cliff - crag.lake) / crag.shore);
  return std::min(land, crag.bed + (land - crag.bed) * shore);
}

struct Cut {
  // From the foot of the walls, negative on the floor.
  float out = 0.0f;
  // From the closest even court, negative inside.
  float even = 0.0f;
};

Cut CutAt(uint32_t seed, const Canyons& canyons, LocalPlace at) {
  auto [even, ragged] = canyons.From(at);
  ragged += canyons.ragged * Fractal(seed + 5300, at.x / 9.0f, at.z / 9.0f, 2);
  return {.out = std::min(even, ragged), .even = even};
}

// How far the plateau reaches, and the width of the slope to the land.
constexpr float kPlateau = 32.0f;
constexpr float kPlateauFalls = 26.0f;

float CanyonHeight(uint32_t seed, const Canyons& canyons, float x, float z,
                   float land) {
  const auto [out, even] = CutAt(seed, canyons, {.x = x, .z = z});
  // Rubble along the walls. The even courts are level.
  const float floor =
      canyons.floor +
      Smooth(even / 6.0f) *
          (0.35f * Fractal(seed + 5310, x / 11.0f, z / 11.0f, 2) +
           0.45f * Smooth((out + 1.8f) / 1.8f));
  if (out <= 0.0f) {
    return floor;
  }
  const float top =
      canyons.top + 3.2f * Fractal(seed + 5320, x / 16.0f, z / 16.0f, 3);
  const float rock = floor + (top - floor) * Smooth(out / canyons.cliff);
  return rock + (land - rock) * Smooth((out - kPlateau) / kPlateauFalls);
}

float IslandHeight(uint32_t seed, float x, float z, float half_size,
                   const IslandShape& shape) {
  const float from_middle = std::sqrt(x * x + z * z);
  // Blend in the land's features from 50 to 110 m, clear of the spawn area.
  const float own = Smooth((from_middle - 50.0f) / 60.0f);
  const Relief& relief = shape.relief;
  const float hills =
      Fractal(seed, x / relief.hill_scale, z / relief.hill_scale, 5);
  const float peaks = std::max(
      Fractal(seed + 101, x / relief.peak_scale, z / relief.peak_scale, 4),
      0.0f);
  float height =
      relief.height + relief.hills * hills + relief.peaks * peaks * peaks;
  if (shape.ridges > 0.0f) {
    const float ridge =
        1.0f - std::abs(Fractal(seed + 405, x / 75.0f, z / 75.0f, 4));
    height += shape.ridges * own * ridge * ridge * ridge;
  }
  if (shape.dunes.height > 0.0f) {
    height += DuneHeight(seed, shape.dunes, {.x = x, .z = z});
  }
  if (shape.ring > 0.0f) {
    // Noise sampled on a circle, which makes the ring continuous.
    const float out = std::max(from_middle, 1.0f);
    const float gap = Smooth(
        (Noise(seed + 406, 3.0f * x / out + 9.0f, 3.0f * z / out + 9.0f) +
         0.35f) /
        0.2f);
    const float off = (from_middle - shape.ring) / 14.0f;
    const float near = std::max(1.0f - off * off / 4.0f, 0.0f);
    height += 11.0f * gap * near * near;
  }
  float cx = x;
  float cz = z;
  if (shape.warp > 0.0f) {
    cx += shape.warp * own * Fractal(seed + 401, x / 110.0f, z / 110.0f, 3);
    cz += shape.warp * own * Fractal(seed + 402, x / 110.0f, z / 110.0f, 3);
  }
  const float diagonal = (cx + cz) * std::numbers::sqrt2_v<float> / 2.0f;
  const float across = (cz - cx) * std::numbers::sqrt2_v<float> / 2.0f;
  // A round island must match the heights of older versions bit by bit.
  const float reach =
      shape.warp == 0.0f && shape.stretch == 1.0f
          ? from_middle
          : std::sqrt(diagonal * diagonal / (shape.stretch * shape.stretch) +
                      across * across * shape.stretch);
  const float coast = Smooth((reach / half_size - relief.coast_falls) / 0.4f);
  height = height * (1.0f - coast) + relief.sea_floor * coast;
  if (shape.skerries > 0.0f) {
    const float rocks = Fractal(seed + 404, x / 22.0f, z / 22.0f, 3) - 0.3f;
    const float offshore = Smooth((reach / half_size - 0.6f) / 0.15f) *
                           (1.0f - Smooth((reach / half_size - 0.95f) / 0.1f));
    height = std::max(
        height, relief.sea_floor + offshore * rocks * shape.skerries * 6.0f);
  }
  if (shape.cone > 0.0f) {
    const float from_cone = std::sqrt((x - shape.cone_x) * (x - shape.cone_x) +
                                      (z - shape.cone_z) * (z - shape.cone_z));
    const float slope =
        std::max(1.0f - from_cone / (3.2f * shape.crater), 0.0f);
    if (slope > 0.0f) {
      height = std::max(
          height,
          shape.cone * slope * std::sqrt(slope) +
              3.0f * slope * Fractal(seed + 407, x / 12.0f, z / 12.0f, 2) +
              relief.sea_floor * (1.0f - slope) * (1.0f - slope));
    }
    // The crater floor is below the sea, which is lava on a land of lava.
    if (from_cone < shape.crater) {
      constexpr float kRim = 1.0f - 1.0f / 3.2f;
      const float rim = shape.cone * kRim * std::sqrt(kRim);
      const float bowl =
          Smooth((from_cone - 0.45f * shape.crater) / (0.55f * shape.crater));
      height = std::min(height, -3.0f + (rim + 3.0f) * bowl);
    }
  }
  if (shape.terraces > 0.0f && height > relief.beach_top) {
    const float step = (height - relief.beach_top) / shape.terraces;
    const float shelf = std::floor(step);
    const float stepped =
        relief.beach_top +
        shape.terraces * (shelf + Smooth((step - shelf - 0.75f) / 0.25f));
    height += (stepped - height) * own;
  }
  // Flatten the clearing in the middle, which follows the town wall.
  const float beyond = shape.town.Beyond({.x = x, .z = z});
  const float meadow = Smooth((from_middle - beyond - (shape.clearing - 4.0f)) /
                              shape.clearing_fade);
  float land = 2.0f + (height - 2.0f) * (shape.clearing_flat +
                                         (1.0f - shape.clearing_flat) * meadow);
  if (shape.town.radius > 0.0f && from_middle > 1e-3f) {
    // Bank under the town wall, lower at the gates.
    const Town& town = shape.town;
    const float edge = TownEdgeOf(seed, town, {.x = x, .z = z});
    const float across = from_middle - edge;
    const float out_x = x / from_middle;
    const float out_z = z / from_middle;
    const float tall =
        town.bank_low +
        town.bank_rise * std::max(Fractal(seed + 702, 2.2f * out_x + 9.0f,
                                          2.2f * out_z + 9.0f, 2) +
                                      0.3f,
                                  0.0f);
    const float way_in = std::min(std::abs(x), std::abs(z));
    const float gap = Smooth((way_in - town.way_in / 2.0f) / 3.0f);
    const float ridge = 1.0f - Smooth(std::abs(across + 0.5f) / 5.5f);
    const float outside =
        Smooth(across / 4.0f) * (1.0f - Smooth((across - 6.0f) / 8.0f)) *
        std::max(Fractal(seed + 703, x / 9.0f, z / 9.0f, 2), 0.0f);
    land += tall * ridge * (0.25f + 0.75f * gap) + 1.6f * outside * gap;
  }
  if (shape.lake.across > 0.0f) {
    const Lake& lake = shape.lake;
    const float dry = 1.0f - Smooth((from_middle - 55.0f) / 10.0f);
    land += std::max(lake.dry - land, 0.0f) * dry;
    // Noise displaces the shore.
    const auto [lake_x, lake_z] = LakeMiddle(seed, lake);
    const float from_lake =
        std::hypot(x - lake_x, z - lake_z) +
        6.0f * Fractal(seed + 601, x / 25.0f, z / 25.0f, 2) +
        lake.ragged * Fractal(seed + 602, x / 11.0f, z / 11.0f, 2);
    const float shore = lake.across / 2.0f;
    // The bank rises 0.5 m per meter beyond the beach.
    const float beach = shore + 2.25f;
    land = std::min(
        land, lake.beach + 0.5f * std::max(from_lake - beach, 0.0f) -
                  (lake.beach - lake.bed) * Smooth((beach - from_lake) / 9.0f));
  }
  const int fjords = static_cast<int>(std::ranges::count_if(
      shape.channels,
      [](const Channel& channel) { return channel.route.empty(); }));
  int fjord = 0;
  for (const Channel& channel : shape.channels) {
    const auto [off, along] = channel.route.empty()
                                  ? FromFjord(seed, fjord++, fjords, x, z)
                                  : FromRoute(channel.route, x, z);
    if (along <= 0.0f) {
      continue;
    }
    const float head = Smooth(along / 25.0f);
    const float width =
        channel.narrowest +
        (channel.widest - channel.narrowest) * Smooth(along / 160.0f);
    const float bank = Smooth((off - width) / channel.banks);
    float bed = channel.bed;
    if (channel.ford > 0.0f && shape.town.radius > 0.0f) {
      const float from_way = std::min(std::abs(x), std::abs(z));
      bed -= (channel.ford + bed) *
             (1.0f - Smooth((from_way - shape.town.way_in / 2.0f) / 3.0f));
    }
    land = std::min(land, bed + (land - bed) * (1.0f - head * (1.0f - bank)));
  }
  for (const Fall& fall : shape.falls) {
    land = FallHeight(fall, x, z, land);
  }
  if (shape.crag.top > 0.0f) {
    land = CragHeight(seed, shape.crag, x, z, land);
  }
  if (!shape.canyons.empty()) {
    land = CanyonHeight(seed, shape.canyons, x, z, land);
  }
  for (const Pad& pad : shape.pads) {
    const float dx = x - pad.x;
    const float dz = z - pad.z;
    const float out = std::sqrt(dx * dx + dz * dz) - pad.radius;
    land = pad.height + (land - pad.height) * Smooth(out / pad.fade);
  }
  return shape.join.empty()
             ? land
             : JoinedHeight(seed, shape.join, {.x = x, .z = z}, land);
}

// Areas without trees and rocks, on the crag, the canyons with their plateau,
// the pads, the dykes and the roads over the necks, and at the bridges.
bool Built(uint32_t seed, const IslandShape& shape, float x, float z) {
  constexpr float kBeforeBridge = 4.0f;
  constexpr float kBesideBridge = 2.0f;
  constexpr float kBesideRoad = 3.0f;
  if (!shape.join.empty()) {
    const Place at{.x = shape.join.middle.x + x, .z = shape.join.middle.z + z};
    if (FromJoinRoads(shape.join, at) < kBesideRoad ||
        DykeTop(seed, shape.join, at) > Terrain::kSeaLevel) {
      return true;
    }
  }
  if (std::ranges::any_of(shape.bridges, [x, z](const Bridge& bridge) {
        return bridge.Away(x, z, kBeforeBridge) < kBesideBridge;
      })) {
    return true;
  }
  if (shape.crag.top > 0.0f &&
      OutOfCrag(seed, shape.crag, {.x = x, .z = z}) < shape.crag.cliff) {
    return true;
  }
  if (!shape.canyons.empty() &&
      CutAt(seed, shape.canyons, {.x = x, .z = z}).out <
          kPlateau + kPlateauFalls) {
    return true;
  }
  if (std::ranges::any_of(
          shape.landmarks, [x, z](const LandmarkGround& ground) {
            return std::hypot(x - ground.x, z - ground.z) < ground.reach;
          })) {
    return true;
  }
  return std::ranges::any_of(shape.pads, [x, z](const Pad& pad) {
    const float dx = x - pad.x;
    const float dz = z - pad.z;
    const float reach = pad.radius + 1.0f;
    return dx * dx + dz * dz < reach * reach;
  });
}

// Rocky area between the crag's edge and the lake, except at the bridge.
bool OnCliff(uint32_t seed, const IslandShape& shape, float x, float z) {
  if (shape.crag.top <= 0.0f) {
    return false;
  }
  constexpr float kFromEdge = 2.5f;
  constexpr float kInTheLake = 3.0f;
  constexpr float kWayOver = 9.0f;
  const float out = OutOfCrag(seed, shape.crag, {.x = x, .z = z});
  return out > kFromEdge && out < shape.crag.cliff + kInTheLake &&
         std::ranges::none_of(shape.pads, [&](const Pad& pad) {
           return std::abs(x - pad.x) < kWayOver && z > shape.crag.z;
         });
}

// The grove of a tree in the band of a seam.
struct InGrove {
  // Null outside of the bands.
  const Grove* grove = nullptr;
  // Tree::wild of the first species.
  int first = 0;
  // Of the usual number of trees there.
  float share = 0.0f;
  Place at;
};

InGrove GroveAt(const IslandShape& shape, LocalPlace at, float roll) {
  const TileJoin& join = shape.join;
  const Place place{.x = join.middle.x + at.x, .z = join.middle.z + at.z};
  auto first = static_cast<int>(shape.wild.size() + shape.old_wood.wild.size());
  for (const Seam& seam : join.seams) {
    const float south = SouthShare(seam.z, place.z);
    const bool within = south > 0.0f && south < 1.0f;
    const GroveMix mix = within ? MixAt(seam.groves, south) : GroveMix();
    const int picked = mix.north + (roll < mix.next ? 1 : 0);
    for (int k = 0; k < static_cast<int>(seam.groves.size()); ++k) {
      if (within && k == picked) {
        return {.grove = &seam.groves[k],
                .first = first,
                .share = mix.share,
                .at = place};
      }
      first += static_cast<int>(seam.groves[k].wild.size());
    }
  }
  return {};
}

// Chance of a rock beside a dyke, on top of those of the land.
float Rubble(uint32_t seed, const TileJoin& join, LocalPlace at) {
  constexpr float kBeside = 0.45f;
  constexpr float kReach = 30.0f;
  if (join.empty()) {
    return 0.0f;
  }
  const float out = FromDyke(
      seed, join, {.x = join.middle.x + at.x, .z = join.middle.z + at.z});
  const float near = 1.0f - Smooth(out / kReach);
  return kBeside * near * near;
}

bool InAnOpening(const IslandShape& shape, float x, float z) {
  return std::ranges::any_of(shape.pads, [x, z](const Pad& pad) {
    const float dx = x - pad.x;
    const float dz = z - pad.z;
    return dx * dx + dz * dz < pad.open * pad.open;
  });
}

// The way out of a gate of the town wall. The gates are on the land's x and z
// axes.
bool BeforeAGate(const Town& town, float x, float z) {
  constexpr float kBeside = 2.5f;
  constexpr float kOut = 12.0f;
  return town.way_in > 0.0f &&
         std::min(std::abs(x), std::abs(z)) < town.way_in / 2.0f + kBeside &&
         std::max(std::abs(x), std::abs(z)) < town.radius + kOut;
}

// A place next to a footprint.
struct Past {
  /// Within the clearance.
  bool inside = false;
  /// Meters outside the footprint, negative on it, with the unit vector that
  /// leads away.
  float away = 0.0f;
  float off_x = 0.0f;
  float off_z = 0.0f;
};

Past PastOf(const Footprint& footprint, float x, float z) {
  const float dx = x - footprint.x;
  const float dz = z - footprint.z;
  if (footprint.round) {
    const float out = std::hypot(dx, dz);
    if (out >= footprint.half_x + footprint.room) {
      return {};
    }
    return {.inside = true,
            .away = out - footprint.half_x,
            .off_x = out > 0.0f ? dx / out : 1.0f,
            .off_z = out > 0.0f ? dz / out : 0.0f};
  }
  const float cosine = std::cos(footprint.yaw);
  const float sine = std::sin(footprint.yaw);
  const float across = dx * cosine + dz * sine;
  const float ahead = dx * sine - dz * cosine;
  if (std::abs(across) >= footprint.half_x + footprint.room ||
      std::abs(ahead) >= footprint.half_z + footprint.room) {
    return {};
  }
  float past_x = std::abs(across) - footprint.half_x;
  float past_z = std::abs(ahead) - footprint.half_z;
  if (past_x <= 0.0f && past_z <= 0.0f) {
    // Off the nearest side.
    const bool sideways = past_x > past_z;
    const float right = sideways ? std::copysign(1.0f, across) : 0.0f;
    const float front = sideways ? 0.0f : std::copysign(1.0f, ahead);
    return {.inside = true,
            .away = std::max(past_x, past_z),
            .off_x = right * cosine + front * sine,
            .off_z = right * sine - front * cosine};
  }
  past_x = std::max(past_x, 0.0f);
  past_z = std::max(past_z, 0.0f);
  const float away = std::hypot(past_x, past_z);
  const float right = std::copysign(past_x / away, across);
  const float front = std::copysign(past_z / away, ahead);
  return {.inside = true,
          .away = away,
          .off_x = right * cosine + front * sine,
          .off_z = right * sine - front * cosine};
}

// Of a grid of samples, as the client places buildings.
float HighestUnder(const Terrain& terrain, const Footprint& footprint) {
  const float half_z = footprint.round ? footprint.half_x : footprint.half_z;
  const float cosine = std::cos(footprint.yaw);
  const float sine = std::sin(footprint.yaw);
  float highest = -std::numeric_limits<float>::infinity();
  for (int i = -2; i <= 2; ++i) {
    for (int j = -2; j <= 2; ++j) {
      const float across = footprint.half_x * static_cast<float>(i) / 2.0f;
      const float ahead = half_z * static_cast<float>(j) / 2.0f;
      highest = std::max(
          highest,
          terrain.Height(footprint.x + across * cosine + ahead * sine,
                         footprint.z + across * sine - ahead * cosine));
    }
  }
  return highest;
}

void Move(Place& place, Place by) {
  place.x += by.x;
  place.z += by.z;
}

template <typename Part>
void MoveEach(std::vector<Part>& parts, Place by) {
  for (Part& part : parts) {
    part.x += by.x;
    part.z += by.z;
  }
}

void MoveEach(std::vector<Bridge>& bridges, Place by) {
  for (Bridge& bridge : bridges) {
    bridge.from_x += by.x;
    bridge.from_z += by.z;
    bridge.to_x += by.x;
    bridge.to_z += by.z;
  }
}

// The town, the lake and the old wood stay, since they have a distance from the
// middle in place of a place. The join is in the world from the start.
void Move(IslandShape& shape, Place by) {
  shape.cone_x += by.x;
  shape.cone_z += by.z;
  for (Channel& channel : shape.channels) {
    MoveEach(channel.route, by);
  }
  MoveEach(shape.falls, by);
  MoveEach(shape.sky_islands, by);
  shape.crag.x += by.x;
  shape.crag.z += by.z;
  for (Canyons::Way& way : shape.canyons.ways) {
    MoveEach(way.through, by);
  }
  for (Canyons::Court& court : shape.canyons.courts) {
    Move(court.middle, by);
    if (court.yard) {
      Move(court.yard->middle, by);
    }
  }
  MoveEach(shape.pads, by);
  shape.crossing.x += by.x;
  shape.crossing.z += by.z;
  for (StoreyPlan& plan : shape.storeys) {
    Move(plan, by.x, by.z);
  }
  MoveEach(shape.bridges, by);
  MoveEach(shape.rooms, by);
  for (Footprint& building : shape.buildings) {
    // The others are relative to a gate.
    if (building.way < 0) {
      building.x += by.x;
      building.z += by.z;
    }
  }
  MoveEach(shape.terminals, by);
  MoveEach(shape.landmarks, by);
}

}  // namespace

void FailOutside(int j, int i, int rows, int columns) {
  LOG(FATAL) << "grid[" << j << ", " << i << "] is outside the " << rows
             << " rows of " << columns;
}

float Canyons::Court::Away(Place at) const {
  return yard ? yard->Away(at)
              : std::sqrt((at.x - middle.x) * (at.x - middle.x) +
                          (at.z - middle.z) * (at.z - middle.z)) -
                    radius;
}

Canyons::Away Canyons::From(LocalPlace at) const {
  Away away;
  for (const Court& court : courts) {
    float& out = court.even ? away.even : away.ragged;
    out = std::min(out, court.Away({.x = at.x, .z = at.z}));
  }
  for (const Way& way : ways) {
    away.ragged = std::min(away.ragged,
                           FromRoute(way.through, at.x, at.z).first - way.half);
  }
  return away;
}

Canyons Canyons::Near(LocalPlace middle, float reach) const {
  // One that is farther from the middle than the closest by more than this is
  // the farther one in all of the reach. The last bits of the distances differ.
  const float over = 2.0f * reach + 0.01f;
  const Away closest = From(middle);
  Canyons near = *this;
  near.ways.clear();
  std::erase_if(near.courts, [&](const Court& court) {
    return court.Away({.x = middle.x, .z = middle.z}) >
           (court.even ? closest.even : closest.ragged) + over;
  });
  for (const Way& way : ways) {
    for (std::size_t k = 1; k < way.through.size(); ++k) {
      Way leg{.half = way.half,
              .through = {way.through[k - 1], way.through[k]}};
      if (FromRoute(leg.through, middle.x, middle.z).first - leg.half <=
          closest.ragged + over) {
        near.ways.push_back(std::move(leg));
      }
    }
  }
  return near;
}

uint32_t TreeSeed(LocalPlace at) {
  return (std::bit_cast<uint32_t>(at.x) * 73856093u) ^
         (std::bit_cast<uint32_t>(at.z) * 19349663u);
}

float Town::Side(LocalPlace at) const { return Course(at).side; }

float Town::Square(LocalPlace at) const { return Course(at).square; }

Town::At Town::Course(LocalPlace at) const {
  const float from_middle = std::sqrt(at.x * at.x + at.z * at.z);
  const float corner = at.x >= 0.0f ? corners[at.z < 0.0f ? 0 : 1]
                                    : corners[at.z < 0.0f ? 3 : 2];
  if (corner <= 0.0f || from_middle < 1e-3f) {
    return {.side = radius};
  }
  const float out_x = std::abs(at.x) / from_middle;
  const float out_z = std::abs(at.z) / from_middle;
  const float straight = radius - corner;
  const float square = std::max(out_x, out_z);
  if (const float side = radius / square;
      side * std::min(out_x, out_z) <= straight) {
    return {.side = side, .square = square};
  }
  // Where the ray leaves the circle of the corner.
  const float along = straight * (out_x + out_z);
  const float past = std::sqrt(std::max(
      along * along + corner * corner - 2.0f * straight * straight, 0.0f));
  return {.side = along + past, .square = past / corner};
}

float Town::Farthest() const {
  return std::max({Side({.x = 1.0f, .z = -1.0f}), Side({.x = 1.0f, .z = 1.0f}),
                   Side({.x = -1.0f, .z = 1.0f}),
                   Side({.x = -1.0f, .z = -1.0f})}) *
         (1.0f + bulge);
}

LocalPlace LakeMiddle(uint32_t seed, const Lake& lake) {
  const float angle = LakeAngle(seed);
  return {.x = lake.out * std::cos(angle), .z = lake.out * std::sin(angle)};
}

float NaturalHeight(uint32_t seed, const IslandShape& shape, LocalPlace at) {
  constexpr float kHalf = kIslandCells * Terrain::kCell / 2.0f;
  return IslandHeight(seed, at.x, at.z, kHalf, shape);
}

Terrain::Terrain()
    : cells_(kBoardCells), corners_((kBoardCells + 1) * (kBoardCells + 1)) {}

std::pair<float, float> FromRoute(const std::vector<Place>& route, float x,
                                  float z) {
  float off = std::numeric_limits<float>::max();
  float along = 0.0f;
  float start = 0.0f;
  for (std::size_t k = 1; k < route.size(); ++k) {
    const Place& from = route[k - 1];
    const float dx = route[k].x - from.x;
    const float dz = route[k].z - from.z;
    const float length = std::sqrt(dx * dx + dz * dz);
    const float share =
        std::clamp(((x - from.x) * dx + (z - from.z) * dz) / (length * length),
                   0.0f, 1.0f);
    const float across_x = x - from.x - share * dx;
    const float across_z = z - from.z - share * dz;
    const float distance = std::sqrt(across_x * across_x + across_z * across_z);
    if (distance < off) {
      off = distance;
      along = start + share * length;
    }
    start += length;
  }
  return {off, along};
}

// All up to MoveTo() is around (0, 0).
Terrain::Terrain(uint32_t seed, const IslandShape& shape, Place middle)
    : seed_(seed),
      shape_(shape),
      local_crag_(shape.crag),
      local_canyons_(shape.canyons),
      cells_(kIslandCells),
      corners_((kIslandCells + 1) * (kIslandCells + 1)) {
  CHECK(shape.join.empty() ||
        (shape.join.middle.x == middle.x && shape.join.middle.z == middle.z))
      << "a tile around " << shape.join.middle.x << ", " << shape.join.middle.z
      << " can't be moved to " << middle.x << ", " << middle.z;
  if (shape.old_wood.across > 0.0f) {
    const float angle = LakeAngle(seed) + std::numbers::pi_v<float>;
    wood_ = {.x = shape.old_wood.out * std::cos(angle),
             .z = shape.old_wood.out * std::sin(angle)};
    wood_reach_ = shape.old_wood.across / 2.0f;
  }
  town_nearest_ = shape.town.radius * (1.0f - shape.town.bulge);
  town_farthest_ = shape.town.Farthest();
  if (!local_canyons_.empty()) {
    IndexCanyons();
  }
  const Grid<float> corners(corners_.data(), cells_ + 1, cells_ + 1);
  for (int j = 0; j <= cells_; ++j) {
    for (int i = 0; i <= cells_; ++i) {
      const float x = i * kCell - half_size();
      const float z = j * kCell - half_size();
      corners[j, i] = IslandHeight(seed, x, z, half_size(), shape);
    }
  }
  if (!shape.sky_islands.empty()) {
    sky_ = std::make_shared<const SkyIslands>(shape, middle);
    DigBasins();
  }
  for (const Footprint& given : shape.buildings) {
    Footprint placed = given;
    if (given.way >= 0) {
      // x is out of the gate and z to the right, facing out.
      const float yaw =
          std::numbers::pi_v<float> / 2.0f * static_cast<float>(given.way % 4);
      const Place wall = WayIn(given.way);
      placed.x = wall.x + given.x * std::cos(yaw) + given.z * std::sin(yaw);
      placed.z = wall.z + given.x * std::sin(yaw) - given.z * std::cos(yaw);
      placed.yaw = yaw + given.yaw;
      placed.way = -1;
    }
    footprints_.push_back(placed);
    tops_.push_back(std::numeric_limits<float>::infinity());
    if (placed.top > 0.0f) {
      tops_.back() = placed.top + HighestUnder(*this, placed);
      if (InTown(placed.x, placed.z)) {
        town_top_ = std::max(town_top_, tops_.back());
      }
    }
  }
  IndexFootprints();
  std::vector<StoreyPlan> plans = shape.storeys;
  const GroundHeight ground = [this](float x, float z) { return Height(x, z); };
  for (Bridge bridge : shape.bridges) {
    Resolve(bridge);
    bridge.piles = PilesOf(bridge, ground);
    plans.push_back(PlanOf(bridge, ground));
    bridges_.push_back(std::move(bridge));
  }
  Sew();
  for (HouseRoom room : shape.rooms) {
    room.level = room.floor + HighestUnder(*this, {.x = room.x,
                                                   .z = room.z,
                                                   .half_x = room.half_x,
                                                   .half_z = room.half_z,
                                                   .yaw = room.yaw});
    plans.push_back(PlanOf(room, ground));
    rooms_.push_back(room);
  }
  Plant();
  Scatter();
  MoveTo(middle);
  for (StoreyPlan& plan : plans) {
    Move(plan, middle.x, middle.z);
  }
  if (sky_ != nullptr) {
    std::ranges::move(PlansOf(*sky_, *this), std::back_inserter(plans));
  }
  if (!plans.empty()) {
    storeys_ = std::make_shared<const Storeys>(std::move(plans));
  }
}

Terrain Terrain::Opened(int stages) const {
  Terrain opened = *this;
  if (storeys_ != nullptr) {
    opened.storeys_ = std::make_shared<const Storeys>(storeys_->Opened(stages));
  }
  return opened;
}

Terrain::Terrain(uint32_t seed, std::vector<Channel> streams,
                 std::vector<float> corners, std::vector<float> out,
                 std::vector<Tree> trees, std::vector<Rock> rocks, Place middle)
    : seed_(seed),
      cells_(kIslandCells),
      corners_(std::move(corners)),
      out_(std::move(out)),
      trees_(std::move(trees)),
      rocks_(std::move(rocks)) {
  shape_.rocks.spacing = kTreeSpacing;
  shape_.channels = std::move(streams);
  tree_squares_ = static_cast<int>(2.0f * half_size() / kTreeSpacing);
  tree_in_.assign(tree_squares_ * tree_squares_, -1);
  for (std::size_t t = 0; t < trees_.size(); ++t) {
    const auto square = [this](float at) {
      return static_cast<int>(std::floor((at + half_size()) / kTreeSpacing));
    };
    tree_in_[square(trees_[t].z) * tree_squares_ + square(trees_[t].x)] =
        static_cast<int>(t);
  }
  rock_squares_ = tree_squares_;
  boulder_in_.assign(rock_squares_ * rock_squares_, -1);
  IndexBoulders();
  MoveTo(middle);
}

void Terrain::DigBasins() {
  // Level ground around the water, toward the hill and down the slope, where
  // it's wider than a cell, as water would show over lower ground.
  constexpr float kLedge = 1.0f;
  constexpr float kShore = 1.5f * kCell;
  // From the banks to the bed, and how far down that is.
  constexpr float kShelf = 2.0f;
  constexpr float kBed = 0.3f;
  // In meters up or down per meter away.
  constexpr float kCut = 0.8f;
  constexpr float kFill = 0.55f;
  // Over the sea.
  constexpr float kDry = 0.4f;
  // As far as the cut and the fill go at most.
  constexpr float kReach = 16.0f;
  constexpr int kSides = 16;
  const Grid<float> corners(corners_.data(), cells_ + 1, cells_ + 1);
  const std::vector<SkyStream>& streams = sky_->streams();
  for (int s = 0; s < std::ssize(streams); ++s) {
    const auto [x, z] = streams[s].foot;
    const float radius = PoolUnder(streams[s].width);
    const float open =
        std::max(shape_.clearing, shape_.town.Farthest()) + radius + kReach;
    if (std::max(std::abs(x), std::abs(z)) + radius + kReach > edge() ||
        x * x + z * z < open * open || Height(x, z) < kSeaLevel ||
        Built(seed_, shape_, x, z)) {
      continue;
    }
    float lowest = Height(x, z);
    bool open_around = true;
    for (int k = 0; k < kSides; ++k) {
      const float turn = static_cast<float>(k) / kSides;
      const float east = SineOfTurn(turn + 0.25f);
      const float south = SineOfTurn(turn);
      lowest = std::min(lowest, Height(x + radius * east, z + radius * south));
      const float far = radius + kReach;
      open_around =
          open_around && !Built(seed_, shape_, x + far * east, z + far * south);
    }
    if (!open_around) {
      continue;
    }
    // Below the middle, as a cut holds on a steeper slope than a fill.
    const float level =
        std::max(0.5f * (lowest + Height(x, z)), kSeaLevel + kDry);
    const auto cell = [this](float at) {
      return static_cast<int>(std::floor((at + half_size()) / kCell));
    };
    for (int j = cell(z - radius - kReach); j <= cell(z + radius + kReach);
         ++j) {
      for (int i = cell(x - radius - kReach); i <= cell(x + radius + kReach);
           ++i) {
        const float dx = i * kCell - half_size() - x;
        const float dz = j * kCell - half_size() - z;
        const float out = std::sqrt(dx * dx + dz * dz);
        const float down = kFill * std::max(out - radius - kShore, 0.0f);
        const float up = kCut * std::max(out - radius - kLedge, 0.0f);
        float& corner = corners[j, i];
        corner = std::clamp(corner, level - down, level + up);
        if (out < radius - kShelf) {
          corner -= kBed;
        }
      }
    }
    basins_.push_back(
        {.x = x, .z = z, .radius = radius, .level = level, .stream = s});
  }
}

bool Terrain::InABasin(float x, float z) const {
  // From the water to a trunk or a rock.
  constexpr float kAround = 1.5f;
  return std::ranges::any_of(basins_, [x, z](const Basin& basin) {
    const float dx = x - basin.x;
    const float dz = z - basin.z;
    const float reach = basin.radius + kAround;
    return dx * dx + dz * dz < reach * reach;
  });
}

void Terrain::MoveTo(Place middle) {
  Move(shape_, middle);
  MoveEach(basins_, middle);
  MoveEach(bridges_, middle);
  MoveEach(rooms_, middle);
  MoveEach(footprints_, middle);
  MoveEach(trees_, middle);
  MoveEach(rocks_, middle);
  IndexFootprints();
  middle_ = middle;
}

void Terrain::IndexFootprints() {
  // Covers what the sums round off. Meters.
  constexpr float kOver = 0.01f;
  std::vector<Bounds> boxes;
  boxes.reserve(footprints_.size());
  for (const Footprint& footprint : footprints_) {
    // The circle around it.
    const float reach =
        std::hypot(footprint.half_x + footprint.room,
                   footprint.round ? 0.0f : footprint.half_z + footprint.room) +
        kOver;
    boxes.push_back({footprint.x - reach, footprint.z - reach,
                     footprint.x + reach, footprint.z + reach});
  }
  footprints_in_ = BoxGrid(boxes);
}

void Terrain::IndexCanyons() {
  constexpr float kHalf = kCanyonSquare / 2.0f;
  canyon_squares_ =
      static_cast<int>(std::ceil(2.0f * half_size() / kCanyonSquare));
  canyons_near_.reserve(static_cast<std::size_t>(canyon_squares_) *
                        static_cast<std::size_t>(canyon_squares_));
  for (int j = 0; j < canyon_squares_; ++j) {
    for (int i = 0; i < canyon_squares_; ++i) {
      canyons_near_.push_back(local_canyons_.Near(
          {.x = static_cast<float>(i) * kCanyonSquare + kHalf - half_size(),
           .z = static_cast<float>(j) * kCanyonSquare + kHalf - half_size()},
          kHalf * std::numbers::sqrt2_v<float>));
    }
  }
}

void Terrain::Sew() {
  const Grid<float> corners(corners_.data(), cells_ + 1, cells_ + 1);
  for (const Seam& seam : shape_.join.seams) {
    const int j = seam.z > shape_.join.middle.z ? cells_ : 0;
    for (int i = 0; i <= cells_; ++i) {
      const float x = shape_.join.middle.x + i * kCell - half_size();
      corners[j, i] = SeamHeight(seed_ - shape_.join.land_seed, seam,
                                 {.x = x, .z = seam.z});
    }
  }
}

void Terrain::Resolve(Bridge& bridge) {
  // Meters from the end to where the ground has the land's height, with the
  // share of the height difference that is added. Short toward the river, which
  // keeps the bed.
  constexpr float kFadeUp = 6.0f;
  constexpr float kFadeDown = 4.0f;
  constexpr float kPerMeterDown = 0.5f;
  constexpr float kDryEnd = 0.4f;
  bridge.from_height = std::max(Height(bridge.from_x, bridge.from_z), kDryEnd);
  bridge.to_height = std::max(Height(bridge.to_x, bridge.to_z), kDryEnd);
  const Grid<float> corners(corners_.data(), cells_ + 1, cells_ + 1);
  const float length = bridge.length();
  const float half = bridge.width / 2.0f;
  const float way_x = (bridge.to_x - bridge.from_x) / length;
  const float way_z = (bridge.to_z - bridge.from_z) / length;
  // Half sizes of the four cells around a corner along the bridge, and of the
  // ground in front of an end along x and z.
  const float cells = kCell * (std::abs(way_x) + std::abs(way_z));
  constexpr float kFront = Bridge::kApproach / 2.0f;
  const float front_x = kFront * std::abs(way_x) + half * std::abs(way_z);
  const float front_z = kFront * std::abs(way_z) + half * std::abs(way_x);
  struct End {
    float x;
    float z;
    float height;
  };
  const std::array<End, 2> ends = {
      End{bridge.from_x - kFront * way_x, bridge.from_z - kFront * way_z,
          bridge.from_height},
      End{bridge.to_x + kFront * way_x, bridge.to_z + kFront * way_z,
          bridge.to_height}};
  for (int j = 0; j <= cells_; ++j) {
    for (int i = 0; i <= cells_; ++i) {
      const float x = i * kCell - half_size();
      const float z = j * kCell - half_size();
      float& land = corners[j, i];
      std::optional<float> level;
      for (const End& end : ends) {
        const float dx = x - end.x;
        const float dz = z - end.z;
        const float out =
            std::max(std::abs(dx * way_x + dz * way_z) - kFront, 0.0f);
        const float aside =
            std::max(std::abs(dz * way_x - dx * way_z) - half, 0.0f);
        // Two rectangles overlap if they do along the axes of both.
        if (out < cells && aside < cells && std::abs(dx) < kCell + front_x &&
            std::abs(dz) < kCell + front_z) {
          level = end.height;
        }
        const float over = land - end.height;
        const float fade =
            over > 0.0f ? kFadeUp + over : kFadeDown - kPerMeterDown * over;
        land = end.height +
               over * Smooth(std::sqrt(out * out + aside * aside) / fade);
      }
      land = level.value_or(land);
    }
  }
}

void Terrain::Plant() {
  tree_squares_ = static_cast<int>(2.0f * half_size() / kTreeSpacing);
  tree_in_.assign(tree_squares_ * tree_squares_, -1);
  std::vector<std::pair<Tree, int>> grown;
  for (int j = 0; j < tree_squares_; ++j) {
    for (int i = 0; i < tree_squares_; ++i) {
      // One hash stream per property. Adding one leaves the others unchanged.
      const auto roll = [this, i, j](uint32_t die) {
        return Fraction(Hash(seed_ + 1000 + die, i, j));
      };
      const float x = i * kTreeSpacing - half_size() +
                      kTreeSpacing * (0.2f + 0.6f * roll(0));
      const float z = j * kTreeSpacing - half_size() +
                      kTreeSpacing * (0.2f + 0.6f * roll(1));
      const InGrove among = GroveAt(shape_, {.x = x, .z = z}, roll(8));
      const TreeSizes& sizes =
          among.grove == nullptr ? shape_.trees : among.grove->trees;
      // Woods where the noise is high, with sparse trees elsewhere.
      const float woods = among.grove == nullptr
                              ? WoodsNoise(seed_, {.x = x, .z = z})
                              : JoinedWoods(seed_, shape_.join, among.at);
      const float share = among.grove == nullptr ? sizes.share : among.share;
      const float chance =
          share * 0.45f * std::clamp(0.5f + 3.0f * woods, 0.05f, 0.95f);
      const float height = Height(x, z);
      if (roll(2) >= chance || height < sizes.lowest ||
          height > sizes.highest ||
          std::sqrt(x * x + z * z) - shape_.town.Beyond({.x = x, .z = z}) <
              shape_.clearing ||
          InFallsWay(shape_, x, z) || Built(seed_, shape_, x, z) ||
          InAnOpening(shape_, x, z) || BeforeAGate(shape_.town, x, z) ||
          InABasin(x, z)) {
        continue;
      }
      const bool has_wood = wood_reach_ > 0.0f && among.grove == nullptr;
      const bool old =
          !has_wood || std::hypot(x - wood_.x, z - wood_.z) < wood_reach_;
      const float giants = has_wood ? shape_.old_wood.giants : sizes.giants;
      const float tall = has_wood ? shape_.old_wood.tall : sizes.tall;
      const float size = roll(5);
      float scale = sizes.size.smallest + sizes.size.spread * roll(4);
      if (old && size < giants) {
        scale = sizes.giant_size.smallest + sizes.giant_size.spread * roll(6);
      } else if (old && size < giants + tall) {
        scale = sizes.tall_size.smallest + sizes.tall_size.spread * roll(6);
      }
      if (BySeam(shape_.join.middle.z + z, TrunkReach({.scale = scale}))) {
        continue;
      }
      const bool in_wood = has_wood && old && !shape_.old_wood.wild.empty();
      const std::vector<uint32_t>& wild = among.grove != nullptr
                                              ? among.grove->wild
                                          : in_wood ? shape_.old_wood.wild
                                                    : shape_.wild;
      // Most trees of a stand are of one species.
      constexpr float kStrays = 0.2f;
      const bool strays = roll(9) < kStrays;
      int species =
          PickWild(wild, strays ? roll(7) : StandRoll(seed_, {.x = x, .z = z}));
      if (species >= 0 && among.grove != nullptr) {
        species += among.first;
      } else if (species >= 0 && in_wood) {
        species += static_cast<int>(shape_.wild.size());
      }
      grown.push_back({{.x = x,
                        .z = z,
                        .yaw = 2.0f * std::numbers::pi_v<float> * roll(3),
                        .scale = scale,
                        .wild = species,
                        .seed = TreeSeed({.x = x, .z = z})},
                       j * tree_squares_ + i});
    }
  }
  // Remove trees that overlap a giant's trunk.
  std::vector<Tree> giants;
  for (const auto& [tree, square] : grown) {
    if (tree.scale >= shape_.trees.giant_size.smallest) {
      giants.push_back(tree);
    }
  }
  for (const auto& [tree, square] : grown) {
    const bool crowded = std::ranges::any_of(giants, [&](const Tree& giant) {
      return giant.scale > tree.scale &&
             std::hypot(giant.x - tree.x, giant.z - tree.z) <
                 TrunkReach(giant) + kRoom;
    });
    if (!crowded) {
      tree_in_[square] = static_cast<int>(trees_.size());
      trees_.push_back(tree);
    }
  }
}

void Terrain::Scatter() {
  const RockScatter& scatter = shape_.rocks;
  if (scatter.spacing <= 0.0f) {
    return;
  }
  rock_squares_ = static_cast<int>(2.0f * half_size() / scatter.spacing);
  boulder_in_.assign(rock_squares_ * rock_squares_, -1);
  const float middle = std::max(shape_.clearing, town());
  std::vector<std::pair<Rock, int>> lying;
  for (int j = 0; j < rock_squares_; ++j) {
    for (int i = 0; i < rock_squares_; ++i) {
      const auto roll = [this, i, j](uint32_t die) {
        return Fraction(Hash(seed_ + kRockDice + die, i, j));
      };
      const float x = i * scatter.spacing - half_size() +
                      scatter.spacing * (0.15f + 0.7f * roll(0));
      const float z = j * scatter.spacing - half_size() +
                      scatter.spacing * (0.15f + 0.7f * roll(1));
      const float out = std::sqrt(x * x + z * z) -
                        shape_.town.Beyond({.x = x, .z = z}) - middle;
      const float height = Height(x, z);
      if (OnCliff(seed_, shape_, x, z)) {
        constexpr float kOnCliffs = 0.4f;
        if (roll(2) < kOnCliffs) {
          lying.push_back({{.x = x,
                            .z = z,
                            .size = 1.8f + 4.2f * roll(4) * roll(4),
                            .yaw = 2.0f * std::numbers::pi_v<float> * roll(5),
                            .seed = Hash(seed_ + kRockDice + 6, i, j)},
                           j * rock_squares_ + i});
        }
        continue;
      }
      if (out < scatter.out || height < kDryRock || InFallsWay(shape_, x, z) ||
          Built(seed_, shape_, x, z) || InABasin(x, z)) {
        continue;
      }
      // More rocks on steep, high and coastal ground, clustered by noise.
      const float across = Height(x + 1.0f, z) - Height(x - 1.0f, z);
      const float down = Height(x, z + 1.0f) - Height(x, z - 1.0f);
      const float slope = std::sqrt(across * across + down * down) / 2.0f;
      const float rocky = Smooth((slope - 0.25f) / 0.5f);
      const float high = Smooth((height - 9.0f) / 5.0f);
      const float coast = 1.0f - Smooth((height - 0.6f) / 1.8f);
      const float field = Smooth(
          (Fractal(seed_ + kRockFields, x / 45.0f, z / 45.0f, 3) + 0.25f) /
          0.5f);
      const float chance = std::min(
          (scatter.chance + scatter.steep * rocky + scatter.high * high +
           scatter.coast * coast +
           Rubble(seed_, shape_.join, {.x = x, .z = z})) *
              (0.25f + 1.5f * field) * Smooth((out - scatter.out) / 20.0f),
          scatter.most);
      if (roll(2) >= chance) {
        continue;
      }
      const float kind = roll(3);
      const float big = roll(4);
      float size = 0.25f + 0.35f * big;
      if (kind < scatter.boulders +
                     scatter.rocky_boulders * std::max(rocky, high) &&
          out >= scatter.boulders_out) {
        size = 2.0f + 2.0f * big * big;
      } else if (kind < 0.5f) {
        size = 0.6f + 0.55f * big;
      }
      if (BySeam(shape_.join.middle.z + z, kRockHalf * size) ||
          NearATrunk(x, z, kRockHalf * size + kRockRoom)) {
        continue;
      }
      lying.push_back({{.x = x,
                        .z = z,
                        .size = size,
                        .yaw = 2.0f * std::numbers::pi_v<float> * roll(5),
                        .seed = Hash(seed_ + kRockDice + 6, i, j)},
                       j * rock_squares_ + i});
    }
  }
  // Place large rocks first. Smaller ones may touch a boulder.
  std::ranges::stable_sort(lying, std::ranges::greater(),
                           [](const auto& rock) { return rock.first.size; });
  std::vector<int> taken(rock_squares_ * rock_squares_, -1);
  const auto clear = [&](const Rock& rock, int i, int j) {
    for (int down = std::max(j - 1, 0);
         down <= std::min(j + 1, rock_squares_ - 1); ++down) {
      for (int across = std::max(i - 1, 0);
           across <= std::min(i + 1, rock_squares_ - 1); ++across) {
        const int other = taken[down * rock_squares_ + across];
        if (other < 0) {
          continue;
        }
        const Rock& lain = rocks_[other];
        const float reach = kRockHalf * (rock.size + lain.size);
        const float apart = rock.size >= kBoulder || lain.size >= kBoulder
                                ? 0.8f * reach
                                : reach + kRockRoom;
        const float dx = lain.x - rock.x;
        const float dz = lain.z - rock.z;
        if (dx * dx + dz * dz < apart * apart) {
          return false;
        }
      }
    }
    return true;
  };
  for (const auto& [rock, square] : lying) {
    if (clear(rock, square % rock_squares_, square / rock_squares_)) {
      taken[square] = static_cast<int>(rocks_.size());
      rocks_.push_back(rock);
    }
  }
  // Small stones around the foot of each boulder.
  const std::size_t boulders = static_cast<std::size_t>(std::ranges::count_if(
      rocks_, [](const Rock& rock) { return rock.size >= kBoulder; }));
  for (std::size_t b = 0; b < boulders; ++b) {
    const Rock boulder = rocks_[b];
    const auto roll = [this, b](int k, uint32_t die) {
      return Fraction(
          Hash(seed_ + kRockDice + 7 + die, static_cast<int32_t>(b), k));
    };
    const int stones = 1 + static_cast<int>(roll(-1, 0) * 2.99f);
    for (int k = 0; k < stones; ++k) {
      const float turn = roll(k, 0) + static_cast<float>(k) / stones;
      const float size = 0.25f + 0.45f * roll(k, 1);
      const float away =
          kRockHalf * (boulder.size + size) * (0.85f + 0.2f * roll(k, 2));
      const float x = boulder.x + away * SineOfTurn(turn + 0.25f);
      const float z = boulder.z + away * SineOfTurn(turn);
      const int i =
          static_cast<int>(std::floor((x + half_size()) / scatter.spacing));
      const int j =
          static_cast<int>(std::floor((z + half_size()) / scatter.spacing));
      const Rock stone{
          .x = x,
          .z = z,
          .size = size,
          .yaw = 2.0f * std::numbers::pi_v<float> * roll(k, 3),
          .seed = Hash(seed_ + kRockDice + 11, static_cast<int32_t>(b), k)};
      if (i < 0 || j < 0 || i >= rock_squares_ || j >= rock_squares_ ||
          std::sqrt(x * x + z * z) - middle < scatter.out ||
          Height(x, z) < kDryRock ||
          NearATrunk(x, z, kRockHalf * size + kRockRoom) ||
          !clear(stone, i, j)) {
        continue;
      }
      rocks_.push_back(stone);
    }
  }
  IndexBoulders();
}

void Terrain::IndexBoulders() {
  const float spacing = shape_.rocks.spacing;
  rock_tops_.assign(
      rocks_.size(),
      {.height = std::numeric_limits<float>::infinity(), .carries = false});
  for (std::size_t r = 0; r < rocks_.size(); ++r) {
    const Rock& rock = rocks_[r];
    if (rock.size < kBoulder) {
      continue;
    }
    if (const Place slope = RockSlope(rock);
        std::sqrt(slope.x * slope.x + slope.z * slope.z) <= kLeaning) {
      RockDice dice(rock.seed);
      const RockTop top = ShapeOfRock(rock.seed, rock.size, dice).top;
      const float cosine = std::cos(rock.yaw);
      const float sine = std::sin(rock.yaw);
      rock_tops_[r] = {.height = RockFoot(rock) + top.height,
                       .along_x = top.along_x * cosine + top.along_z * sine,
                       .along_z = top.along_z * cosine - top.along_x * sine};
    } else {
      rock_tops_[r].height = RockFoot(rock) + rock.size;
    }
    const int i =
        static_cast<int>(std::floor((rock.x + half_size()) / spacing));
    const int j =
        static_cast<int>(std::floor((rock.z + half_size()) / spacing));
    boulder_in_[j * rock_squares_ + i] = static_cast<int>(r);
  }
}

float Terrain::TrunkReach(const Tree& tree) {
  // Approximates the height of the client's tree model.
  const float tall = std::max(tree.scale, 1.8f + 0.55f * tree.scale);
  return kTrunk * std::max(1.0f, tall / kTallest);
}

float Terrain::TreeHeight(const Tree& tree) const {
  float height = kTreeHeight;
  // Below 0 once a list has had the species.
  int left = tree.wild;
  const auto look = [&](const std::vector<uint32_t>& species,
                        const std::vector<float>& heights) {
    if (left >= 0 && left < std::ssize(species) && left < std::ssize(heights)) {
      height = heights[left];
    }
    left = left < std::ssize(species) ? -1
                                      : left - static_cast<int>(species.size());
  };
  look(shape_.wild, shape_.wild_heights);
  look(shape_.old_wood.wild, shape_.old_wood.wild_heights);
  for (const Seam& seam : shape_.join.seams) {
    for (const Grove& grove : seam.groves) {
      look(grove.wild, grove.wild_heights);
    }
  }
  return tree.scale * height;
}

float Fall::back() const { return std::max(1.5f * height, 14.0f); }

float Fall::side() const {
  return width / 2.0f + std::max(0.5f * height, 5.0f);
}

// Forward is (sin, -cos) of facing, right is (cos, sin). North is -z.
std::pair<float, float> Fall::Out(float px, float pz) const {
  const float dx = px - x;
  const float dz = pz - z;
  return {dx * std::sin(facing) - dz * std::cos(facing),
          dx * std::cos(facing) + dz * std::sin(facing)};
}

std::pair<float, float> Fall::At(float out, float across) const {
  return {x + out * std::sin(facing) + across * std::cos(facing),
          z - out * std::cos(facing) + across * std::sin(facing)};
}

float Terrain::Height(float x, float z) const {
  return Between(corners_, x, z);
}

Terrain::Patch Terrain::PatchOf(Place least, Place most) const {
  const Place from = corner();
  const auto cell = [this](float meters) {
    return std::clamp(static_cast<int>(std::floor(meters / kCell)), 0,
                      cells_ - 1);
  };
  return {.left = cell(least.x - from.x),
          .top = cell(least.z - from.z),
          .right = cell(most.x - from.x) + 1,
          .bottom = cell(most.z - from.z) + 1};
}

bool Terrain::HasGroundIn(Place least, Place most) const {
  if (out_.empty()) {
    return true;
  }
  const Grid<const float> out(out_.data(), cells_ + 1, cells_ + 1);
  const Patch patch = PatchOf(least, most);
  // A triangle with ground has a corner on it.
  for (int j = patch.top; j <= patch.bottom; ++j) {
    for (int i = patch.left; i <= patch.right; ++i) {
      if (out[j, i] <= 0.0f) {
        return true;
      }
    }
  }
  return false;
}

Terrain::Heights Terrain::HeightsIn(Place least, Place most) const {
  const Grid<const float> at(corners_.data(), cells_ + 1, cells_ + 1);
  const Patch patch = PatchOf(least, most);
  const float first = at[patch.top, patch.left];
  Heights heights{.lowest = first, .highest = first};
  for (int j = patch.top; j <= patch.bottom; ++j) {
    for (int i = patch.left; i <= patch.right; ++i) {
      heights.lowest = std::min(heights.lowest, at[j, i]);
      heights.highest = std::max(heights.highest, at[j, i]);
    }
  }
  return heights;
}

float Terrain::Between(const std::vector<float>& corners, float x,
                       float z) const {
  const Grid<const float> at(corners.data(), cells_ + 1, cells_ + 1);
  const Place from = corner();
  const float across = (x - from.x) / kCell;
  const float down = (z - from.z) / kCell;
  const int i = std::clamp(static_cast<int>(std::floor(across)), 0, cells_ - 1);
  const int j = std::clamp(static_cast<int>(std::floor(down)), 0, cells_ - 1);
  const float u = std::clamp(across - i, 0.0f, 1.0f);
  const float v = std::clamp(down - j, 0.0f, 1.0f);
  const float top_left = at[j, i];
  const float top_right = at[j, i + 1];
  const float bottom_left = at[j + 1, i];
  const float bottom_right = at[j + 1, i + 1];
  return InCell(u, v, top_left, top_right, bottom_left, bottom_right);
}

float Terrain::RockReach(const Rock& rock) { return 0.42f * rock.size; }

float Terrain::RockFoot(const Rock& rock) const {
  constexpr int kAround = 6;
  const float out = kRockFoot * rock.size;
  float ground = Height(rock.x, rock.z);
  for (int k = 0; k < kAround; ++k) {
    const float angle =
        2.0f * std::numbers::pi_v<float> * static_cast<float>(k) / kAround;
    ground = std::min(ground, Height(rock.x + out * std::cos(angle),
                                     rock.z + out * std::sin(angle)));
  }
  return ground;
}

Place Terrain::RockSlope(const Rock& rock) const {
  const float out = kRockFoot * rock.size;
  return {.x = (Height(rock.x + out, rock.z) - Height(rock.x - out, rock.z)) /
               (2.0f * out),
          .z = (Height(rock.x, rock.z + out) - Height(rock.x, rock.z - out)) /
               (2.0f * out)};
}

bool Terrain::Walkable(float x, float z) const {
  return GroundFree(x, z) && !InTheWall(x, z);
}

bool Terrain::GroundFree(float x, float z) const {
  const float ground = Height(x, z);
  return Free(x, z, ground, shape_.wading, ground);
}

bool Terrain::Passable(float x, float z, float deepest, float level) const {
  return Free(x, z, Height(x, z), deepest, level) && !InTheWall(x, z);
}

bool Terrain::Free(float x, float z, float ground, float deepest,
                   float level) const {
  return Clear(x, z, ground, deepest) &&
         (storeys() == nullptr ||
          (storeys()->GroundOpen(x, z, ground < kSeaLevel - shape_.wading) &&
           !storeys()->Blocked(x, z, level)));
}

bool Terrain::Clear(float x, float z, float ground, float deepest) const {
  if (!OnTheGrid(x, z) || !HasGround(x, z) || ground < kSeaLevel - deepest ||
      InATree(x, z) || OnABoulder(x, z) || OnAFootprint(x, z, false) ||
      AtATerminal(x, z)) {
    return false;
  }
  // The foot of the cliff is under water, which a swimmer reaches.
  return ground < kSeaLevel - shape_.wading || !OnTheCliff(x, z);
}

bool Terrain::Swimmable(float x, float z) const {
  const Position at{.x = x, .z = z};
  return Swims(at) && Passable(x, z, kAnyDepth, Rest(at));
}

float Terrain::Rest(Position at) const {
  const float under = Height(at);
  return at.storey != 0 || shape_.liquid.floats <= 0.0f
             ? under
             : std::max(under, kSeaLevel - shape_.liquid.floats);
}

float Terrain::Depth(Position at) const {
  return at.storey != 0 ? 0.0f : std::max(kSeaLevel - Level(at), 0.0f);
}

bool Terrain::Swims(Position at) const {
  return at.storey == 0 && !Aloft(at) && shape_.liquid.floats > 0.0f &&
         Height(at.x.metres(), at.z.metres()) <
             kSeaLevel - shape_.liquid.floats;
}

Position Terrain::Clamped(Position at) const {
  if (at.height < Coordinate()) {
    const float bed = Height(at) - Rest(at);
    at.height = std::max(at.height, Coordinate(std::min(bed, 0.0f)));
  }
  return at;
}

bool Terrain::Carry(float x, float z, float level, Room& room) const {
  const auto passes = [&room, level](float top, bool carries, float past,
                                     float off_x, float off_z) {
    const float raised = std::max(top, room.rest + kLeastTop);
    if (raised > level + Storeys::kLip) {
      return false;
    }
    if (raised > room.under) {
      const bool perched = carries && past <= Storeys::kPerch;
      room.under = raised;
      room.carries = carries;
      room.off_x = perched ? 0.0f : off_x;
      room.off_z = perched ? 0.0f : off_z;
    }
    return true;
  };
  for (const uint16_t k : footprints_in_.Around(x, z)) {
    const Footprint& footprint = footprints_[k];
    if (footprint.hollow) {
      continue;
    }
    const Past past = PastOf(footprint, x, z);
    if (past.inside && !passes(tops_[k], footprint.carries, past.away,
                               past.off_x, past.off_z)) {
      return false;
    }
  }
  // Off the middle of a round solid that's flat up to `flat` from there.
  const auto passes_round = [&passes, x, z](const RockTop& top, float middle_x,
                                            float middle_z, float flat) {
    const float dx = x - middle_x;
    const float dz = z - middle_z;
    const float out = std::sqrt(dx * dx + dz * dz);
    return passes(top.height + top.along_x * dx + top.along_z * dz, top.carries,
                  out - flat, out > 0.0f ? dx / out : 1.0f,
                  out > 0.0f ? dz / out : 0.0f);
  };
  if (const Rock* boulder = BoulderAt(x, z);
      boulder != nullptr &&
      !passes_round(rock_tops_[boulder - rocks_.data()], boulder->x, boulder->z,
                    kRockFlat * boulder->size)) {
    return false;
  }
  if (const Tree* tree = TreeAt(x, z);
      tree != nullptr &&
      !passes_round({.height = Height(tree->x, tree->z) + TreeHeight(*tree),
                     .carries = false},
                    tree->x, tree->z, 0.0f)) {
    return false;
  }
  if (const Terminal* terminal = TerminalAt(x, z);
      terminal != nullptr &&
      !passes_round(
          {.height = Height(terminal->x, terminal->z) + Terminal::kTall,
           .carries = false},
          terminal->x, terminal->z, 0.0f)) {
    return false;
  }
  if (InTheWall(x, z)) {
    // Of the battlements above the wall.
    constexpr float kMerlons = 1.0f;
    const Town& town = shape_.town;
    const LocalPlace at = Local(x, z);
    const float out = std::sqrt(at.x * at.x + at.z * at.z);
    const float middle = TownEdge(x, z) + (town.wall_out - town.wall_in) / 2.0f;
    const float way = std::copysign(1.0f / out, out - middle);
    return passes(Height(x, z) + town.wall_height + kMerlons, false, 0.0f,
                  at.x * way, at.z * way);
  }
  if (OnADyke(x, z) && Height(x, z) >= kSeaLevel - shape_.wading) {
    // Off the rock and into the tile.
    return passes(Height(x, z), false, 0.0f, 0.0f,
                  z < middle_.z ? 1.0f : -1.0f);
  }
  return true;
}

float Terrain::Inset(Position at) const {
  if (at.storey != 0 || !Aloft(at)) {
    return 0.0f;
  }
  const float x = at.x.metres();
  const float z = at.z.metres();
  const Rock* boulder = BoulderAt(x, z);
  return boulder != nullptr
             ? RockReach(*boulder) - std::hypot(x - boulder->x, z - boulder->z)
             : 0.0f;
}

std::optional<Room> Terrain::RoomAt(int storey, Coordinate to_x,
                                    Coordinate to_z, float level) const {
  const float x = to_x.metres();
  const float z = to_z.metres();
  const float ground = Height(x, z);
  const float rest = shape_.liquid.floats > 0.0f
                         ? std::max(ground, kSeaLevel - shape_.liquid.floats)
                         : ground;
  const bool deep = ground < kSeaLevel - shape_.wading;
  Room room{.rest = rest, .under = rest};
  if (storeys() != nullptr && storeys()->Has(x, z)) {
    const std::optional<Room> found =
        storeys()->RoomAt(storey, level, x, z, rest, deep);
    if (!found || found->storey != 0) {
      return found;
    }
    room = *found;
  }
  if (!OnTheGrid(x, z) || !HasGround(x, z) ||
      (deep ? shape_.liquid.floats <= 0.0f : FromCanyons(x, z) > 0.0f)) {
    return std::nullopt;
  }
  const bool cliff = !deep && OnACrag(x, z);
  if (cliff) {
    room.under = std::max(room.under, rest + kLeastTop);
    if (room.under > level + Storeys::kLip) {
      return std::nullopt;
    }
    room.carries = false;
  }
  // Closed by a solid, or by a top too close under a floor or a bridge.
  if (!Carry(x, z, level, room) || room.under > room.over) {
    return std::nullopt;
  }
  // Off a rock there too, whose side can face the crag and hold a body.
  if (cliff && !room.carries) {
    std::tie(room.off_x, room.off_z) = OffTheCrag(x, z);
  }
  return room;
}

std::pair<float, float> Terrain::OffTheCrag(float x, float z) const {
  constexpr float kNearby = 0.5f;
  const float dx = FromCrag(x + kNearby, z) - FromCrag(x - kNearby, z);
  const float dz = FromCrag(x, z + kNearby) - FromCrag(x, z - kNearby);
  const float length = std::sqrt(dx * dx + dz * dz);
  return length > 0.0f ? std::pair(dx / length, dz / length)
                       : std::pair(1.0f, 0.0f);
}

float Terrain::FromCrag(float x, float z) const {
  return local_crag_.top > 0.0f ? OutOfCrag(seed_, local_crag_, Local(x, z))
                                : std::numeric_limits<float>::infinity();
}

float Terrain::FromCanyons(float x, float z) const {
  if (local_canyons_.empty()) {
    return -std::numeric_limits<float>::infinity();
  }
  const LocalPlace at = Local(x, z);
  const float half = half_size();
  if (!(std::abs(at.x) < half && std::abs(at.z) < half)) {
    return CutAt(seed_, local_canyons_, at).out;
  }
  const int i = static_cast<int>((at.x + half) / kCanyonSquare);
  const int j = static_cast<int>((at.z + half) / kCanyonSquare);
  return CutAt(seed_, canyons_near_[j * canyon_squares_ + i], at).out;
}

bool Terrain::OnACrag(float x, float z) const {
  const float out = FromCrag(x, z);
  return (out > 0.0f && out < shape_.crag.cliff) || FromCanyons(x, z) > 0.0f;
}

bool Terrain::OnTheCliff(float x, float z) const {
  return OnACrag(x, z) || OnADyke(x, z);
}

bool Terrain::BySeam(float z, float within) const {
  return std::ranges::any_of(shape_.join.seams, [&](const Seam& seam) {
    return std::abs(z - seam.z) <= within;
  });
}

bool Terrain::OnADyke(float x, float z) const {
  // The land can be higher than a dyke that reaches it. A cell flattens the
  // rock by less than this.
  constexpr float kOverIt = 2.5f;
  return !shape_.join.empty() &&
         Height(x, z) < DykeTop(seed_, shape_.join, {.x = x, .z = z}) + kOverIt;
}

float Terrain::Height(Position at) const {
  const float x = at.x.metres();
  const float z = at.z.metres();
  if (at.storey != 0 && storeys() != nullptr) {
    if (const std::optional<float> floor = storeys()->Height(at.storey, x, z)) {
      return *floor;
    }
  }
  return Height(x, z);
}

bool Terrain::Walkable(Position at) const {
  const float x = at.x.metres();
  const float z = at.z.metres();
  if (at.storey == 0) {
    return Walkable(x, z);
  }
  if (storeys() == nullptr) {
    return false;
  }
  const std::optional<float> floor = storeys()->Height(at.storey, x, z);
  return floor && !storeys()->Blocked(x, z, *floor);
}

std::optional<Position> Terrain::Standing(Position at) const {
  if (Walkable(at)) {
    return at;
  }
  at.storey = 0;
  if (Walkable(at)) {
    return at;
  }
  if (storeys() != nullptr) {
    for (const int storey : storeys()->storeys()) {
      at.storey = storey;
      if (Walkable(at)) {
        return at;
      }
    }
  }
  return std::nullopt;
}

std::optional<Position> Terrain::Placed(Position at) const {
  const float x = at.x.metres();
  const float z = at.z.metres();
  if (at.storey == 0 && !Aloft(at) && shape_.liquid.floats > 0.0f &&
      Passable(x, z, kAnyDepth, Rest(at))) {
    return Clamped(at);
  }
  if (Aloft(at)) {
    if (const std::optional<Room> room =
            RoomAt(at.storey, at.x, at.z, Level(at));
        room && room->under > room->rest) {
      at.storey = room->storey;
      at.height = room->under - room->rest;
      return at;
    }
  }
  at.height = {};
  return Standing(at);
}

std::optional<int> Terrain::Step(Position from, Coordinate to_x,
                                 Coordinate to_z, float deepest) const {
  const float x = to_x.metres();
  const float z = to_z.metres();
  if (shape_.liquid.floats <= 0.0f) {
    deepest = std::min(deepest, shape_.wading);
  }
  const float ground = Height(x, z);
  if (storeys() == nullptr || !storeys()->Has(x, z)) {
    return from.storey == 0 && Clear(x, z, ground, deepest) && !InTheWall(x, z)
               ? std::optional<int>(0)
               : std::nullopt;
  }
  // The water carries a swimmer at the same level over a deeper bed.
  const bool deep = ground < kSeaLevel - shape_.wading;
  const float level = Level(from);
  const float under =
      deep ? std::max(ground, std::min(level, kSeaLevel - shape_.liquid.floats))
           : ground;
  const std::optional<Storeys::Footing> found =
      storeys()->Find(from.storey, level, x, z, under, deep);
  if (!found) {
    return std::nullopt;
  }
  // The height found on the ground is `under`.
  const bool open = (found->storey != 0 ||
                     (Clear(x, z, ground, deepest) && !InTheWall(x, z))) &&
                    !storeys()->Blocked(x, z, found->height);
  return open ? std::optional<int>(found->storey) : std::nullopt;
}

Position Terrain::Within(Position at) const {
  float over = at.height.metres();
  if (over <= kOverhead) {
    return Grounded(at);
  }
  const float level = Level(at);
  if (const std::optional<Room> room = RoomAt(at.storey, at.x, at.z, level)) {
    over = level - room->under;
  }
  at.height = Coordinate(std::max(over - kOverhead, 0.0f));
  return at;
}

void Terrain::set_drift(std::vector<float> lifts) {
  if (drift_ == nullptr) {
    drift_ = std::make_shared<std::vector<float>>();
  }
  *drift_ = std::move(lifts);
}

std::optional<float> Terrain::DriftingTop(float x, float z, float from) const {
  const int island = drift_ != nullptr ? sky_->At(x, z) : -1;
  if (island < 0) {
    return std::nullopt;
  }
  const std::optional<float> rest = sky_->Top(x, z);
  if (!rest) {
    return std::nullopt;
  }
  const float top = *rest + (*drift_)[island];
  return top <= from ? std::optional(top) : std::nullopt;
}

float Terrain::HeightUnder(float x, float y, float z) const {
  if (const auto top = DriftingTop(x, z, y + Storeys::kStep)) {
    return *top;
  }
  const float ground = Height(x, z);
  if (storeys() == nullptr || !storeys()->Has(x, z)) {
    return ground;
  }
  return storeys()->Under(y, x, z, ground).height;
}

Position Terrain::Under(float x, float y, float z) const {
  Position under{.x = x, .z = z};
  if (DriftingTop(x, z, y + Storeys::kStep)) {
    under.storey = SkyIslands::kStorey;
  } else if (storeys() != nullptr && storeys()->Has(x, z)) {
    under.storey = storeys()->Under(y, x, z, Height(x, z)).storey;
  }
  return under;
}

float Terrain::Top(float x, float z, float from) const {
  if (const auto top = DriftingTop(x, z, from + Storeys::kShelter)) {
    return *top;
  }
  const float ground = Height(x, z);
  if (storeys() == nullptr) {
    return ground;
  }
  return std::max(ground, storeys()->Top(x, z, from).value_or(ground));
}

bool Terrain::OnSkyIsland(Position at) const {
  return sky_ != nullptr && at.storey == SkyIslands::kStorey &&
         sky_->Top(at.x.metres(), at.z.metres()).has_value();
}

bool Terrain::InTheWall(float x, float z) const {
  const Town& town = shape_.town;
  if (town.wall_in <= 0.0f && town.wall_out <= 0.0f) {
    return false;
  }
  const float from_middle = FromMiddle(x, z);
  // A meter across the wall is less than two away from the middle.
  if (from_middle < town_nearest_ - 2.0f * town.wall_in ||
      from_middle > town_farthest_ + 2.0f * town.wall_out) {
    return false;
  }
  const float past = (from_middle - TownEdge(x, z)) * town.Square(Local(x, z));
  if (past < -town.wall_in || past > town.wall_out) {
    return false;
  }
  // The gates are on the land's x and z axes.
  const float half = town.way_in / 2.0f;
  const LocalPlace at = Local(x, z);
  const bool north_south = std::abs(at.z) >= std::abs(at.x);
  return std::abs(north_south ? at.x : at.z) >= half;
}

float Terrain::LowestFlight(float x, float z) const {
  const FlightRules& flight = shape_.flight;
  if (town() <= 0.0f) {
    return -std::numeric_limits<float>::infinity();
  }
  const float outside = FromMiddle(x, z) - TownEdge(x, z);
  if (outside >= flight.town_slope) {
    return -std::numeric_limits<float>::infinity();
  }
  const float share =
      1.0f - std::clamp(outside / flight.town_slope, 0.0f, 1.0f);
  const float eased = share * share * (3.0f - 2.0f * share);
  return std::lerp(Height(x, z), town_top_ + flight.over_town, eased);
}

Place Terrain::WayIn(int way) const {
  const float yaw =
      std::numbers::pi_v<float> / 2.0f * static_cast<float>(way % 4);
  const float out_x = std::sin(yaw);
  const float out_z = -std::cos(yaw);
  const float edge = TownEdgeOf(seed_, shape_.town, {.x = out_x, .z = out_z});
  return InWorld({.x = edge * out_x, .z = edge * out_z});
}

Place Terrain::WallAt(float angle) const {
  const float x = std::cos(angle);
  const float z = std::sin(angle);
  const float edge = TownEdgeOf(seed_, shape_.town, {.x = x, .z = z});
  return InWorld({.x = edge * x, .z = edge * z});
}

bool Terrain::InABuilding(float x, float z) const {
  return OnAFootprint(x, z, true);
}

bool Terrain::OnAFootprint(float x, float z, bool hollow) const {
  return std::ranges::any_of(footprints_in_.Around(x, z), [&](uint16_t k) {
    const Footprint& footprint = footprints_[k];
    return (hollow || !footprint.hollow) && PastOf(footprint, x, z).inside;
  });
}

int Terrain::RoomWith(float x, float z, float grow) const {
  for (std::size_t k = 0; k < rooms_.size(); ++k) {
    if (rooms_[k].Has(x, z, grow)) {
      return static_cast<int>(k);
    }
  }
  return -1;
}

const Terminal* Terrain::TerminalAt(float x, float z) const {
  const auto at =
      std::ranges::find_if(shape_.terminals, [&](const Terminal& terminal) {
        return std::hypot(x - terminal.x, z - terminal.z) < Terminal::kReach;
      });
  return at != shape_.terminals.end() ? &*at : nullptr;
}

const Tree* Terrain::TreeAt(float x, float z) const {
  const Place from = corner();
  const int i = static_cast<int>(std::floor((x - from.x) / kTreeSpacing));
  const int j = static_cast<int>(std::floor((z - from.z) / kTreeSpacing));
  const Grid<const int> squares(tree_in_.data(), tree_squares_, tree_squares_);
  // A trunk in a neighboring square can overlap.
  for (int down = std::max(j - 1, 0);
       down <= std::min(j + 1, tree_squares_ - 1); ++down) {
    for (int across = std::max(i - 1, 0);
         across <= std::min(i + 1, tree_squares_ - 1); ++across) {
      const int tree = squares[down, across];
      if (tree >= 0 && std::hypot(trees_[tree].x - x, trees_[tree].z - z) <
                           TrunkReach(trees_[tree])) {
        return &trees_[tree];
      }
    }
  }
  return nullptr;
}

const Rock* Terrain::BoulderAt(float x, float z) const {
  if (rock_squares_ == 0) {
    return nullptr;
  }
  const float spacing = shape_.rocks.spacing;
  const Place from = corner();
  const int i = static_cast<int>(std::floor((x - from.x) / spacing));
  const int j = static_cast<int>(std::floor((z - from.z) / spacing));
  const Grid<const int> squares(boulder_in_.data(), rock_squares_,
                                rock_squares_);
  // A boulder's radius is under 2 m, which reaches the neighboring squares.
  for (int down = std::max(j - 1, 0);
       down <= std::min(j + 1, rock_squares_ - 1); ++down) {
    for (int across = std::max(i - 1, 0);
         across <= std::min(i + 1, rock_squares_ - 1); ++across) {
      const int boulder = squares[down, across];
      if (boulder < 0) {
        continue;
      }
      const Rock& rock = rocks_[boulder];
      const float reach = RockReach(rock);
      const float dx = rock.x - x;
      const float dz = rock.z - z;
      if (dx * dx + dz * dz < reach * reach) {
        return &rock;
      }
    }
  }
  return nullptr;
}

bool Terrain::NearATrunk(float x, float z, float room) const {
  const Place from = corner();
  const int i = static_cast<int>(std::floor((x - from.x) / kTreeSpacing));
  const int j = static_cast<int>(std::floor((z - from.z) / kTreeSpacing));
  const Grid<const int> squares(tree_in_.data(), tree_squares_, tree_squares_);
  // Two squares, for the combined reach of a boulder and a giant's trunk.
  for (int down = std::max(j - 2, 0);
       down <= std::min(j + 2, tree_squares_ - 1); ++down) {
    for (int across = std::max(i - 2, 0);
         across <= std::min(i + 2, tree_squares_ - 1); ++across) {
      const int tree = squares[down, across];
      if (tree < 0) {
        continue;
      }
      const float reach = TrunkReach(trees_[tree]) + room;
      const float dx = trees_[tree].x - x;
      const float dz = trees_[tree].z - z;
      if (dx * dx + dz * dz < reach * reach) {
        return true;
      }
    }
  }
  return false;
}

float Terrain::FromTrunks(float x, float z, float far) const {
  if (trees_.empty()) {
    return far;
  }
  const Place from = corner();
  const int i = static_cast<int>(std::floor((x - from.x) / kTreeSpacing));
  const int j = static_cast<int>(std::floor((z - from.z) / kTreeSpacing));
  const Grid<const int> squares(tree_in_.data(), tree_squares_, tree_squares_);
  // A square more, for the reach of a giant's trunk.
  const int out = 2 + static_cast<int>(far / kTreeSpacing);
  float nearest = far;
  for (int down = std::max(j - out, 0);
       down <= std::min(j + out, tree_squares_ - 1); ++down) {
    for (int across = std::max(i - out, 0);
         across <= std::min(i + out, tree_squares_ - 1); ++across) {
      if (const int index = squares[down, across]; index >= 0) {
        const Tree& tree = trees_[index];
        nearest = std::min(nearest, std::hypot(tree.x - x, tree.z - z) -
                                        (TrunkReach(tree) - kTrunk / 2.0f));
      }
    }
  }
  return nearest;
}

bool Terrain::InTown(float x, float z) const {
  const float from_middle = FromMiddle(x, z);
  return town() > 0.0f && from_middle < town_farthest_ &&
         (from_middle < town_nearest_ || from_middle < TownEdge(x, z));
}

float Terrain::TownEdge(float x, float z) const {
  return TownEdgeOf(seed_, shape_.town, Local(x, z));
}

}  // namespace nanommo
