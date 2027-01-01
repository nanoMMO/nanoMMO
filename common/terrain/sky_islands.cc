#include "common/terrain/sky_islands.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include "common/terrain/height_field.h"
#include "common/terrain/noise.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {

namespace {

constexpr int kCells = 256;
constexpr float kHalf = kCells * Terrain::kCell / 2.0f;
constexpr float kSquare = Terrain::kTreeSpacing;

// Depth of a stream, and of its surface below the top.
constexpr float kBed = 0.6f;
constexpr float kBelow = 0.3f;
// From the water to the undisturbed ground.
constexpr float kBanks = 3.5f;
// Distance to the edge of grid corners away from all islands.
constexpr float kFar = 1000.0f;
// From the lip of a fall to where it lands.
constexpr float kAhead = 5.0f;
// Height of the cliff at the edge.
constexpr float kRim = 2.4f;

float Smooth(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float Unit(uint32_t hash) {
  return static_cast<float>(hash >> 8) * (1.0f / 16777216.0f);
}

float Length(float x, float z) { return std::sqrt(x * x + z * z); }

// Forward is (sin, -cos) of a direction in turns. North is -z.
Place Forward(float turn) {
  return {.x = SineOfTurn(turn), .z = -SineOfTurn(turn + 0.25f)};
}

}  // namespace

SkyIslands::SkyIslands(const IslandShape& shape, Place middle)
    : islands_(shape.sky_islands),
      lowest_(std::numeric_limits<float>::max()),
      highest_(std::numeric_limits<float>::lowest()) {
  for (int k = 0; k < std::ssize(islands_); ++k) {
    spurs_.push_back(SpursOf(k));
    for (const SkyIsland::Fall& fall : islands_[k].falls) {
      streams_.push_back(StreamOf(k, fall));
    }
  }
  const int across = kCells + 1;
  std::vector<float> corners(across * across, 0.0f);
  // Level around each island, up to halfway to the next.
  for (int c = 0; c < across * across && !islands_.empty(); ++c) {
    const int i = c % across;
    const int j = c / across;
    const float x = i * Terrain::kCell - kHalf;
    const float z = j * Terrain::kCell - kHalf;
    corners[c] = std::ranges::min(islands_, {}, [&](const SkyIsland& island) {
                   return Length(x - island.x, z - island.z);
                 }).height;
  }
  std::vector<float> outs(across * across, kFar);
  std::vector<Tree> trees;
  std::vector<Rock> rocks;
  for (int k = 0; k < std::ssize(islands_); ++k) {
    const SkyIsland& island = islands_[k];
    // One cell past the edge, for the triangles that cross it.
    const float reach = island.reach() + 2.0f * Terrain::kCell;
    const auto cell = [](float at, float size) {
      return static_cast<int>(std::floor((at + kHalf) / size));
    };
    for (int j = std::max(cell(island.z - reach, Terrain::kCell), 0);
         j <= std::min(cell(island.z + reach, Terrain::kCell) + 1, kCells);
         ++j) {
      for (int i = std::max(cell(island.x - reach, Terrain::kCell), 0);
           i <= std::min(cell(island.x + reach, Terrain::kCell) + 1, kCells);
           ++i) {
        const float x = i * Terrain::kCell - kHalf;
        const float z = j * Terrain::kCell - kHalf;
        const float out = Out(k, x, z);
        if (out >= outs[j * across + i]) {
          continue;
        }
        const float top = TopAt(k, x, z, out);
        outs[j * across + i] = out;
        corners[j * across + i] = top;
        if (out < Terrain::kCell) {
          lowest_ = std::min(lowest_, top);
          highest_ = std::max(highest_, top);
        }
      }
    }
    const auto taken = [&](float x, float z, float room) {
      const float open = 0.5f * island.open;
      if (open > 0.0f && Length(x - island.x, z - island.z) < open + room) {
        return true;
      }
      return std::ranges::any_of(streams_, [&](const SkyStream& stream) {
        const float away = FromRoute(stream.route, x, z).first;
        const Place& spring = stream.route.front();
        return stream.island == k &&
               (away < 0.5f * stream.width + room ||
                Length(x - spring.x, z - spring.z) < stream.pool + room);
      });
    };
    const std::size_t planted = trees.size();
    const std::size_t laid = rocks.size();
    for (int j = cell(island.z - reach, kSquare);
         j <= cell(island.z + reach, kSquare); ++j) {
      for (int i = cell(island.x - reach, kSquare);
           i <= cell(island.x + reach, kSquare); ++i) {
        const auto roll = [&](uint32_t die) {
          return Unit(Hash(island.seed + 100 + die, i, j));
        };
        const float x = i * kSquare - kHalf + kSquare * (0.2f + 0.6f * roll(0));
        const float z = j * kSquare - kHalf + kSquare * (0.2f + 0.6f * roll(1));
        const float out = Out(k, x, z);
        const float groves = Fractal(island.seed + 40, x / 15.0f, z / 15.0f, 2);
        if (out < -2.2f && !taken(x, z, 1.6f) &&
            roll(2) <
                island.trees * std::clamp(1.0f + 2.4f * groves, 0.1f, 2.0f)) {
          trees.push_back({.x = x,
                           .z = z,
                           .yaw = 2.0f * std::numbers::pi_v<float> * roll(3),
                           .scale = shape.trees.size.smallest +
                                    shape.trees.size.spread * roll(4),
                           .wild = PickWild(shape.wild, roll(5)),
                           .seed = TreeSeed({.x = x, .z = z})});
          continue;
        }
        const float big = roll(7);
        const float size =
            roll(8) < 0.3f ? 1.3f + 1.6f * big * big : 0.3f + 0.7f * big;
        // More rocks towards the edge.
        const float chance =
            island.rocks * (0.4f + 1.2f * Smooth(1.0f + out / 9.0f));
        if (out > -0.5f * size - 0.8f || roll(6) >= chance ||
            taken(x, z, 0.6f * size)) {
          continue;
        }
        const bool crowded =
            std::any_of(trees.begin() + static_cast<std::ptrdiff_t>(planted),
                        trees.end(),
                        [&](const Tree& tree) {
                          return Length(tree.x - x, tree.z - z) <
                                 Terrain::TrunkReach(tree) + 0.6f * size + 0.3f;
                        }) ||
            std::any_of(rocks.begin() + static_cast<std::ptrdiff_t>(laid),
                        rocks.end(), [&](const Rock& rock) {
                          return Length(rock.x - x, rock.z - z) <
                                 0.6f * (rock.size + size);
                        });
        if (!crowded) {
          rocks.push_back({.x = x,
                           .z = z,
                           .size = size,
                           .yaw = 2.0f * std::numbers::pi_v<float> * roll(9),
                           .seed = Hash(island.seed + 110, i, j)});
        }
      }
    }
  }
  std::vector<Channel> channels;
  for (const SkyStream& stream : streams_) {
    const Place& spring = stream.route.front();
    channels.push_back({.narrowest = stream.pool,
                        .widest = stream.pool,
                        .banks = kBanks,
                        .bed = stream.level - kBed,
                        .route = {spring, {spring.x + 0.1f, spring.z}}});
    channels.push_back({.narrowest = 0.5f * stream.width,
                        .widest = 0.5f * stream.width,
                        .banks = kBanks,
                        .bed = stream.level - kBed,
                        .route = stream.route});
  }
  ground_ = std::make_unique<const Terrain>(
      shape.sky_islands.empty() ? 0u : islands_.front().seed,
      std::move(channels), std::move(corners), std::move(outs),
      std::move(trees), std::move(rocks), middle);
  // All of it was around (0, 0) up to here.
  const auto move = [middle](Place& at) {
    at.x += middle.x;
    at.z += middle.z;
  };
  for (SkyIsland& island : islands_) {
    island.x += middle.x;
    island.z += middle.z;
  }
  for (std::vector<SkySpur>& spurs : spurs_) {
    for (SkySpur& spur : spurs) {
      move(spur.at);
    }
  }
  for (SkyStream& stream : streams_) {
    std::ranges::for_each(stream.route, move);
    move(stream.lip);
  }
}

int SkyIslands::At(float x, float z) const {
  if (!ground_->HasGround(x, z)) {
    return -1;
  }
  int nearest = -1;
  float least = std::numeric_limits<float>::max();
  for (int k = 0; k < std::ssize(islands_); ++k) {
    const float out = Out(k, x, z);
    if (out < least) {
      least = out;
      nearest = k;
    }
  }
  return nearest;
}

std::optional<float> SkyIslands::Top(float x, float z) const {
  return ground_->HasGround(x, z) ? std::optional<float>(ground_->Height(x, z))
                                  : std::nullopt;
}

std::optional<float> SkyIslands::Underside(float x, float z) const {
  const int island = At(x, z);
  return island >= 0 ? std::optional<float>(islands_[island].height -
                                            Depth(island, x, z))
                     : std::nullopt;
}

float SkyIslands::Out(int island, float x, float z) const {
  const SkyIsland& of = islands_[island];
  const float dx = x - of.x;
  const float dz = z - of.z;
  const Place forward = Forward(of.facing);
  const float half = 0.5f * of.across;
  const float u = (dx * forward.x + dz * forward.z) / half;
  const float v = (dz * forward.x - dx * forward.z) / (half * of.wide);
  const float r = Length(u, v);
  if (r < 1e-3f) {
    return -half * of.wide;
  }
  // Noise sampled on a circle, which makes the edge continuous.
  const float edge =
      1.0f + of.ragged * (0.72f * Noise(of.seed + 1, 1.6f * u / r + 5.0f,
                                        1.6f * v / r + 5.0f) +
                          0.28f * Noise(of.seed + 2, 5.0f * u / r + 9.0f,
                                        5.0f * v / r + 9.0f));
  return Length(dx, dz) * (1.0f - edge / r);
}

float SkyIslands::TopAt(int island, float x, float z, float out) const {
  const SkyIsland& of = islands_[island];
  const float half = 0.5f * of.across * of.wide;
  const float inner = Smooth(-out / (0.5f * half));
  // The knoll is above the last spur.
  const Place& knoll = spurs_[island].back().at;
  const float hump =
      1.0f - Smooth(Length(x - knoll.x, z - knoll.z) / (0.8f * half));
  float top =
      of.hills * inner *
      (0.55f * hump + 0.45f * Fractal(of.seed + 3, x / 17.0f, z / 17.0f, 3));
  const float open = 0.5f * of.open;
  if (open > 0.0f) {
    top *= Smooth((Length(x - of.x, z - of.z) - open) / 6.0f);
  }
  // The turf hangs over the edge.
  top -= 0.9f * Smooth(1.0f + out / 3.0f) +
         0.35f * std::clamp(out, 0.0f, 2.0f * Terrain::kCell);
  for (const SkyStream& stream : streams_) {
    if (stream.island != island) {
      continue;
    }
    const Place& spring = stream.route.front();
    const float away =
        std::min(FromRoute(stream.route, x, z).first - 0.5f * stream.width,
                 Length(x - spring.x, z - spring.z) - stream.pool);
    const float bank = 0.25f - kBelow;
    top = std::lerp(bank, top, Smooth((away - 0.8f) / kBanks));
    top = std::lerp(-kBelow - kBed, top, Smooth((away + 0.6f) / 1.6f));
  }
  return of.height + top;
}

SkyStream SkyIslands::StreamOf(int island, const SkyIsland::Fall& fall) const {
  constexpr int kLegs = 6;
  const SkyIsland& of = islands_[island];
  const Place way = Forward(fall.facing);
  // Out() is linear along a ray from the center.
  const float edge = 1.0f - Out(island, of.x + way.x, of.z + way.z);
  const float from =
      std::max(0.5f * of.open + 0.9f * fall.width + 3.0f, 0.16f * edge);
  const uint32_t seed =
      of.seed + 60 + static_cast<uint32_t>(360.0f * fall.facing);
  SkyStream stream{.island = island,
                   .level = of.height - kBelow,
                   .width = fall.width,
                   .pool = 0.9f * fall.width,
                   .route = {},
                   .lip = {.x = of.x + edge * way.x, .z = of.z + edge * way.z},
                   .facing = fall.facing,
                   .foot = {.x = of.x + (edge + kAhead) * way.x,
                            .z = of.z + (edge + kAhead) * way.z}};
  for (int k = 0; k <= kLegs; ++k) {
    const float share = static_cast<float>(k) / kLegs;
    const float ahead = std::lerp(from, edge + 3.0f, share);
    // Straight towards the edge.
    const float aside = 0.4f * (edge - from) * (1.0f - share) * (1.0f - share) *
                        Noise(seed, 3.0f * share, 0.5f);
    stream.route.push_back({.x = of.x + ahead * way.x - aside * way.z,
                            .z = of.z + ahead * way.z + aside * way.x});
  }
  return stream;
}

std::vector<SkySpur> SkyIslands::SpursOf(int island) const {
  const SkyIsland& of = islands_[island];
  const float half = 0.5f * of.across;
  const Place forward = Forward(of.facing);
  const int count = std::clamp(3 + static_cast<int>(of.across / 11.0f), 3, 9);
  std::vector<SkySpur> spurs;
  for (int k = 0; k < count; ++k) {
    const auto roll = [&](uint32_t die) {
      return Unit(Hash(of.seed + 20 + die, k, 0));
    };
    // The golden angle spreads the spurs around the center.
    const float turn = roll(0) * 0.12f + 0.381966f * static_cast<float>(k);
    const float away = k == 0 ? 0.1f + 0.16f * roll(1) : 0.3f + 0.34f * roll(1);
    const float along = half * away * SineOfTurn(turn + 0.25f);
    const float across = half * of.wide * away * SineOfTurn(turn);
    spurs.push_back(
        {.at = {.x = of.x + along * forward.x - across * forward.z,
                .z = of.z + along * forward.z + across * forward.x},
         .radius = half * of.wide * (k == 0 ? 0.78f : 0.3f + 0.28f * roll(2)),
         .length = of.deep * (k == 0 ? 1.0f : 0.42f + 0.36f * roll(3))});
  }
  return spurs;
}

float SkyIslands::Depth(int island, float x, float z) const {
  const SkyIsland& of = islands_[island];
  const float in = std::max(-Out(island, x, z), 0.0f);
  const float half = 0.5f * of.across * of.wide;
  const float rest = 1.0f - std::min(in / (0.6f * half), 1.0f);
  const float belly = kRim + 0.3f * of.deep * (1.0f - rest * rest);
  float depth = belly;
  for (const SkySpur& spur : spurs_[island]) {
    const float t = std::max(
        1.0f - Length(x - spur.at.x, z - spur.at.z) / spur.radius, 0.0f);
    const float taper = t * (0.4f + 0.6f * t) * std::min(in / 3.0f, 1.0f);
    depth = std::max(depth, std::lerp(belly, spur.length, taper));
  }
  return depth;
}

std::vector<StoreyPlan> PlansOf(const SkyIslands& sky, const Terrain& land) {
  constexpr float kCell = Terrain::kCell;
  // Meters. How far trunks and boulders go into the ground, and the least
  // thickness of the rock.
  constexpr float kFoot = 1.0f;
  constexpr float kThick = 0.5f;
  // From the edge to the rock. Whoever falls past the edge keeps clear of it.
  constexpr float kRim = 0.6f;
  const Terrain& ground = sky.ground();
  const Place corner = ground.corner();
  std::vector<StoreyPlan> plans;
  for (int k = 0; k < std::ssize(sky.islands()); ++k) {
    const SkyIsland& island = sky.islands()[k];
    // Corners of the grid around the island, with room for the cells that the
    // edge crosses.
    const auto first = [&](float middle) {
      return std::max(static_cast<int>((middle - island.reach()) / kCell) - 1,
                      0);
    };
    const auto last = [&](float middle) {
      return std::min(static_cast<int>((middle + island.reach()) / kCell) + 2,
                      ground.cells());
    };
    const Place from_corner{.x = island.x - corner.x, .z = island.z - corner.z};
    const int left = first(from_corner.x);
    const int top = first(from_corner.z);
    const Place northwest = ground.CornerAt(left, top);
    HeightField field{.x0 = northwest.x,
                      .z0 = northwest.z,
                      .cell = kCell,
                      .across = last(from_corner.x) - left + 1,
                      .down = last(from_corner.z) - top + 1};
    std::vector<std::optional<float>> bottoms;
    for (int j = 0; j < field.down; ++j) {
      for (int i = 0; i < field.across; ++i) {
        const float x = field.x0 + static_cast<float>(i) * kCell;
        const float z = field.z0 + static_cast<float>(j) * kCell;
        const float out = ground.OutAt(left + i, top + j);
        field.heights.push_back(ground.Corner(left + i, top + j));
        // The grid can reach over a neighbor, which has a plan for itself.
        const bool own = sky.At(x, z) == k;
        field.outs.push_back(own ? out : std::abs(out));
        bottoms.push_back(own && out <= -kRim ? sky.Underside(x, z)
                                              : std::nullopt);
      }
    }
    StoreyPlan plan;
    for (int j = 0; j + 1 < field.down; ++j) {
      for (int i = 0; i + 1 < field.across; ++i) {
        const int corner = j * field.across + i;
        float low = std::numeric_limits<float>::lowest();
        float high = std::numeric_limits<float>::max();
        for (const int at : {corner, corner + 1, corner + field.across,
                             corner + field.across + 1}) {
          low = std::max(
              low, bottoms[at].value_or(std::numeric_limits<float>::max()));
          high = std::min(high, field.heights[at]);
        }
        high -= Storeys::kSlab;
        if (high - low > kThick) {
          plan.solids.push_back(
              {.x = field.x0 + (static_cast<float>(i) + 0.5f) * kCell,
               .z = field.z0 + (static_cast<float>(j) + 0.5f) * kCell,
               .half_x = kCell / 2.0f,
               .half_z = kCell / 2.0f,
               .low = low,
               .high = high,
               .whole = true});
        }
      }
    }
    const auto stand = [&](float x, float z, float reach, float high,
                           bool carries) {
      if (sky.At(x, z) != k) {
        return;
      }
      plan.solids.push_back({.round = true,
                             .x = x,
                             .z = z,
                             .outer = std::max(reach - Storeys::kBody, 0.0f),
                             .low = ground.Height(x, z) - kFoot,
                             .high = high,
                             .whole = true,
                             .open = true,
                             .carries = carries});
    };
    for (const Tree& tree : ground.trees()) {
      stand(tree.x, tree.z, Terrain::TrunkReach(tree),
            ground.Height(tree.x, tree.z) + land.TreeHeight(tree), false);
    }
    for (int r = 0; r < std::ssize(ground.rocks()); ++r) {
      const Rock& rock = ground.rocks()[r];
      // Pebbles are walked over.
      if (!ground.Walkable(rock.x, rock.z)) {
        const RockTop& top = ground.RockTopAt(r);
        stand(rock.x, rock.z, Terrain::RockReach(rock), top.height,
              top.carries);
      }
    }
    plan.floors.push_back(
        {.storey = SkyIslands::kStorey,
         .field = std::make_shared<const HeightField>(std::move(field))});
    plans.push_back(std::move(plan));
  }
  return plans;
}

}  // namespace nanommo
