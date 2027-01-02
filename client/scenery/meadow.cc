#include "client/scenery/meadow.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/scenery/campfires.h"
#include "client/scenery/castle/courts.h"
#include "client/scenery/ground.h"
#include "client/scenery/paving.h"
#include "client/scenery/roads.h"
#include "common/content/crossing.h"
#include "common/content/plowed_fields.h"
#include "common/terrain/lands.h"
#include "common/terrain/noise.h"
#include "common/terrain/tiles.h"

namespace nanommo {

namespace {

// Apart from the seeds of the terrain's noise.
constexpr uint32_t kPatches = 5101;
constexpr uint32_t kBald = 5201;
constexpr uint32_t kEdges = 5301;

// In meters.
constexpr float kBaldAcross = 5.0f;
constexpr float kGateBare = 5.8f;
constexpr float kFireBare = 1.6f;
constexpr float kWallGrass = 5.0f;
constexpr float kPastTown = 34.0f;

float Ramp(float value, float from, float to) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// The value of the noise that `share` of a land's patches are over.
float Over(uint32_t seed, float share) {
  constexpr int kSamples = 64;
  std::vector<float> values;
  values.reserve(kSamples * kSamples);
  for (int j = 0; j < kSamples; ++j) {
    for (int i = 0; i < kSamples; ++i) {
      values.push_back(Fractal(seed, 0.37f * static_cast<float>(i),
                               0.37f * static_cast<float>(j), 2));
    }
  }
  const auto place = static_cast<std::size_t>(
      (1.0f - share) * static_cast<float>(values.size() - 1));
  std::ranges::nth_element(values, values.begin() + place);
  return values[place];
}

}  // namespace

Meadow::Meadow(const Terrain& terrain, const world::Turf& turf,
               const world::Land& own, int land, std::span<const Brook> brooks,
               const Borderland& borderland)
    : middle_(terrain.middle()),
      corner_(terrain.corner()),
      seed_(terrain.seed()),
      side_(static_cast<int>(2.0f * terrain.half_size() / kCell)),
      tiles_(static_cast<int>(std::ceil(2.0f * terrain.half_size() / kTile))),
      spots_(static_cast<std::size_t>(side_) * side_),
      map_(static_cast<std::size_t>(tiles_) * tiles_) {
  if (turf.cover() <= 0.0f && borderland.empty()) {
    return;
  }
  if (turf.cover() > 0.0f) {
    Sow(terrain, turf, BeltsOf(land), OriginOf(terrain), 0, side_, spots_);
  }
  SowNeighbors(terrain, borderland);
  Shade(terrain, turf);
  Fence(own);
  Wear(terrain, own, land);
  Water(brooks);
  Tally(terrain);
}

void Meadow::Sow(const Terrain& terrain, const world::Turf& turf,
                 const Belts& belts, const NoiseOrigin& origin, int first,
                 int last, std::vector<Spot>& spots) const {
  constexpr float kSoft = 0.1f;
  // In meters, over which it thickens above its lowest and thins out on top.
  constexpr float kThickens = 0.12f;
  constexpr float kThins = 1.5f;
  const float share = turf.tall();
  const float over = Over(origin.seed + kPatches, share);
  const int corners = terrain.cells() + 1;
  std::vector<float> ups(static_cast<std::size_t>(corners) * corners);
  for (int j = 0; j < corners; ++j) {
    for (int i = 0; i < corners; ++i) {
      ups[j * corners + i] = GroundNormal(terrain, i, j).y;
    }
  }
  for (int j = first; j < last; ++j) {
    for (int i = 0; i < side_; ++i) {
      const auto [x, z] = Middle(i, j);
      if (!terrain.HasGround(x, z)) {
        continue;
      }
      const float height = BeltHeight(terrain, terrain.Height(x, z));
      if (height <= turf.lowest() || height >= turf.highest()) {
        continue;
      }
      const float across = (x - corner_.x) / Terrain::kCell;
      const float down = (z - corner_.z) / Terrain::kCell;
      const int ci = static_cast<int>(across);
      const int cj = static_cast<int>(down);
      const float u = across - static_cast<float>(ci);
      const float v = down - static_cast<float>(cj);
      const float up = std::lerp(
          std::lerp(ups[cj * corners + ci], ups[cj * corners + ci + 1], u),
          std::lerp(ups[(cj + 1) * corners + ci],
                    ups[(cj + 1) * corners + ci + 1], u),
          v);
      const float green =
          Ramp(GrassShare(height, up, belts), 0.35f, 0.8f) *
          Ramp(height, turf.lowest(), turf.lowest() + kThickens) *
          Ramp(turf.highest() - height, 0.0f, kThins);
      if (green <= 0.0f) {
        continue;
      }
      Spot& spot = spots[j * side_ + i];
      const LocalPlace own = origin.Local(x, z);
      const float bald = Fractal(origin.seed + kBald, own.x / kBaldAcross,
                                 own.z / kBaldAcross, 2);
      const float cover =
          turf.cover() +
          1.6f * std::min(turf.cover(), 1.0f - turf.cover()) * bald;
      spot.cover = green * std::clamp(cover, 0.0f, 1.0f);
      spot.vigor = std::lerp(0.6f, 1.0f, green);
      if (share > 0.0f) {
        const float patch =
            Fractal(origin.seed + kPatches, own.x / turf.patch(),
                    own.z / turf.patch(), 2);
        spot.tall =
            share >= 1.0f ? 1.0f : Ramp(patch, over - kSoft, over + kSoft);
        spot.tall *= green;
      }
    }
  }
}

void Meadow::SowNeighbors(const Terrain& terrain,
                          const Borderland& borderland) {
  for (const Borderland::Neighbor& next : borderland.neighbors()) {
    const auto row = [&](float z) {
      return std::clamp(static_cast<int>((z - corner_.z) / kCell), 0, side_);
    };
    const int first = row(next.seam - 0.5f * kBlendBand);
    const int last = row(next.seam + 0.5f * kBlendBand);
    std::vector<std::vector<Spot>> spots;
    for (const Borderland::Ground& ground : next.grounds) {
      spots.emplace_back(spots_.size());
      if (ground.turf.cover() > 0.0f) {
        Sow(terrain, ground.turf, ground.look.belts, ground.origin, first, last,
            spots.back());
      }
    }
    for (int j = first; j < last; ++j) {
      for (int i = 0; i < side_; ++i) {
        const auto [x, z] = Middle(i, j);
        const Borderland::Mix mix =
            Borderland::MixAt(next, borderland.South(next, x, z));
        const std::size_t k = static_cast<std::size_t>(j) * side_ + i;
        const Spot& north = spots[mix.north][k];
        const Spot& south = spots[mix.north + 1][k];
        Spot& spot = spots_[k];
        spot.cover = std::lerp(north.cover, south.cover, mix.next);
        spot.tall = std::lerp(north.tall, south.tall, mix.next);
        spot.vigor = std::lerp(north.vigor, south.vigor, mix.next);
      }
    }
  }
}

template <typename Visit>
void Meadow::Around(float x, float z, float reach, const Visit& visit) {
  const auto square = [this](float past) {
    return std::clamp(static_cast<int>(std::floor(past / kCell)), 0, side_ - 1);
  };
  const int bottom = square(z + reach - corner_.z);
  const int right = square(x + reach - corner_.x);
  for (int j = square(z - reach - corner_.z); j <= bottom; ++j) {
    for (int i = square(x - reach - corner_.x); i <= right; ++i) {
      const Place at = Middle(i, j);
      visit(spots_[j * side_ + i], at.x, at.z);
    }
  }
}

float Meadow::Ragged(float x, float z, float across) const {
  return Noise(seed_ + kEdges, (x - middle_.x) / across,
               (z - middle_.z) / across);
}

void Meadow::Clear(float x, float z, float bare, float full) {
  Around(x, z, full + 3.0f, [&](Spot& spot, float px, float pz) {
    const float away = std::hypot(px - x, pz - z);
    const float left = Ramp(away, bare, full);
    spot.cover *= left;
    spot.vigor *= std::lerp(0.6f, 1.0f, left);
    spot.tall *= Ramp(away, full, full + 3.0f);
  });
}

void Meadow::Shade(const Terrain& terrain, const world::Turf& turf) {
  // In meters from a trunk.
  constexpr float kDeep = 2.0f;
  constexpr float kEnds = 5.0f;
  if (turf.shade() <= 0.0f) {
    return;
  }
  for (const Tree& tree : terrain.trees()) {
    const float trunk = Terrain::TrunkReach(tree);
    Around(tree.x, tree.z, trunk + kEnds, [&](Spot& spot, float x, float z) {
      const float shade =
          turf.shade() * (1.0f - Ramp(std::hypot(x - tree.x, z - tree.z),
                                      trunk + kDeep, trunk + kEnds));
      spot.cover = std::min(spot.cover, 1.0f - 0.5f * shade);
      spot.tall = std::min(spot.tall, 1.0f - shade);
    });
  }
}

void Meadow::Fence(const world::Land& own) {
  // In meters, over which a pasture's grass turns into what's round it.
  constexpr float kHem = 3.0f;
  for (const world::Pasture& pasture : own.pastures()) {
    const float reach = pasture.across() / 2.0f;
    Around(pasture.x(), pasture.z(), reach + kHem,
           [&](Spot& spot, float x, float z) {
             const float ragged = 1.5f * Ragged(x, z, 3.0f);
             const float inside =
                 1.0f -
                 Ramp(std::hypot(x - pasture.x(), z - pasture.z()) + ragged,
                      reach - kHem, reach);
             if (pasture.grass() == world::Pasture::BARE) {
               spot.cover *= 1.0f - inside;
               spot.tall *= 1.0f - inside;
             } else {
               const float tall =
                   pasture.grass() == world::Pasture::TALL ? 1.0f : 0.0f;
               spot.tall = std::lerp(spot.tall, tall, inside);
             }
           });
  }
}

void Meadow::Water(std::span<const Brook> brooks) {
  for (const Brook& brook : brooks) {
    for (const Brook::Step& step : brook.steps) {
      const float half = std::max(step.left, step.right);
      Around(step.at.x, step.at.z, half + 1.5f,
             [&](Spot& spot, float x, float z) {
               const float away =
                   brook.Away(x, z, 1.5f) + 0.3f * Ragged(x, z, 1.5f);
               spot.cover = std::min(spot.cover, Ramp(away, 0.15f, 0.8f));
             });
    }
  }
}

void Meadow::Wear(const Terrain& terrain, const world::Land& own, int land) {
  for (const Tree& tree : terrain.trees()) {
    // Between the roots up to the bark, where the feet of players don't come.
    const float bark = 0.75f * Terrain::TrunkReach(tree);
    Around(tree.x, tree.z, bark + kNear + 1.0f,
           [&](Spot& spot, float x, float z) {
             const float away = std::hypot(x - tree.x, z - tree.z) - bark;
             spot.cover *= Ramp(away, -0.4f, 0.9f);
             spot.wood = std::clamp(away, 0.0f, spot.wood);
           });
  }
  for (const Rock& rock : terrain.rocks()) {
    if (rock.size >= Terrain::kBoulder) {
      Around(rock.x, rock.z, rock.size, [&](Spot& spot, float x, float z) {
        spot.cover *= Ramp(std::hypot(x - rock.x, z - rock.z), 0.2f * rock.size,
                           0.6f * rock.size);
      });
    }
  }
  if (terrain.hovering()) {
    for (const Channel& stream : terrain.shape().channels) {
      const Place& from = stream.route.front();
      const Place& to = stream.route.back();
      Around((from.x + to.x) / 2.0f, (from.z + to.z) / 2.0f,
             std::hypot(to.x - from.x, to.z - from.z) + stream.widest + 2.0f,
             [&](Spot& spot, float x, float z) {
               const float away = FromRoute(stream.route, x, z).first;
               spot.cover *= Ramp(away - stream.widest, 0.0f, 0.9f);
             });
    }
  }
  for (const Gate& gate : Gates()) {
    if (gate.land == land) {
      Clear(gate.place.x, gate.place.z, kGateBare, kGateBare + 1.5f);
    }
  }
  if (const Paved paved(own.town().paving()); !paved.empty()) {
    const float town = 1.6f * terrain.town();
    Around(middle_.x, middle_.z, town, [&](Spot& spot, float x, float z) {
      spot.cover *= Ramp(-paved.Inside(x, z), 0.1f, 1.1f);
    });
  }
  if (own.has_crossing()) {
    const world::Crossing& crossing = own.crossing();
    const float steps = crossing.across() / 2.0f + kCrossingSteps;
    Clear(crossing.x(), crossing.z(), steps - 0.1f, steps + 0.6f);
  }
  for (const Vector3& fire : CampfireSpots(terrain, own.town())) {
    Clear(fire.x, fire.z, kFireBare, kFireBare + 1.5f);
  }
  for (const world::PlowedField& field : own.plowed_fields()) {
    const FieldPlan plan(field);
    const LandmarkGround ground = GroundOf(field);
    Around(ground.x, ground.z, ground.reach, [&](Spot& spot, float x, float z) {
      // Short and thin between the rows, or they would drown in it.
      constexpr float kBetween = 0.45f;
      const float outside = plan.Outside(x, z);
      const float off =
          std::max(outside, plan.At(x, z).past - FieldPlan::kLine);
      spot.cover *= Ramp(off + 0.4f * Ragged(x, z, 2.0f), -0.6f, 0.3f) *
                    std::lerp(kBetween, 1.0f, Ramp(outside, -0.5f, 0.5f));
      spot.tall *= Ramp(outside, 0.0f, 2.0f);
    });
  }
  for (const Fall& fall : terrain.shape().falls) {
    Around(fall.x, fall.z, fall.back() + fall.width,
           [&](Spot& spot, float x, float z) {
             const auto [out, right] = fall.Out(x, z);
             if (out < 2.0f) {
               const float bank = fall.width / 2.0f + 1.0f;
               spot.cover *= Ramp(std::abs(right), bank, bank + 1.0f);
             }
           });
  }
  for (const Footprint& footprint : terrain.footprints()) {
    const float reach = std::hypot(footprint.half_x, footprint.half_z);
    Around(footprint.x, footprint.z, reach + 2.0f,
           [&](Spot& spot, float x, float z) {
             const float dx = x - footprint.x;
             const float dz = z - footprint.z;
             float away = std::hypot(dx, dz) - footprint.half_x;
             if (!footprint.round) {
               const float across =
                   dx * std::cos(footprint.yaw) + dz * std::sin(footprint.yaw);
               const float ahead =
                   dx * std::sin(footprint.yaw) - dz * std::cos(footprint.yaw);
               away = std::max(std::abs(across) - footprint.half_x,
                               std::abs(ahead) - footprint.half_z);
             }
             spot.cover *= Ramp(away, 0.5f, 1.6f);
           });
  }
  for (const world::Road& road : own.roads()) {
    const float half = road.width() / 2.0f;
    for (const RoadStep& step : RoadPath(road)) {
      Around(step.at.x, step.at.y, half + 3.0f,
             [&](Spot& spot, float x, float z) {
               const float away = std::hypot(x - step.at.x, z - step.at.y) +
                                  0.5f * Ragged(x, z, 2.0f);
               spot.cover =
                   std::min(spot.cover, Ramp(away, half - 0.6f, half + 0.7f));
               spot.tall =
                   std::min(spot.tall, Ramp(away, half + 0.6f, half + 2.2f));
             });
    }
  }
  for (const Bridge& bridge : terrain.bridges()) {
    const auto [x, z] = bridge.At(bridge.length() / 2.0f, 0.0f);
    Around(x, z, bridge.length() / 2.0f + 2.0f,
           [&](Spot& spot, float at_x, float at_z) {
             spot.cover *= Ramp(bridge.Away(at_x, at_z, 0.3f), 0.2f, 1.0f);
           });
  }
  if (own.has_castle()) {
    const Courts courts(own.castle());
    const Rectangle& ground = courts.ground();
    const float x = ground.x + ground.width / 2.0f;
    const float z = ground.y + ground.height / 2.0f;
    constexpr float kWayIn = 20.0f;
    Around(x, z, std::max(ground.width, ground.height) / 2.0f + kWayIn,
           [&](Spot& spot, float at_x, float at_z) {
             if (!courts.Grass(at_x, at_z) || courts.Built(at_x, at_z, -0.4f)) {
               spot.cover = 0.0f;
             } else if (courts.Cover(at_x, at_z)) {
               // Mown.
               spot.tall = 0.0f;
             }
           });
  }
  if (terrain.town() <= 0.0f) {
    return;
  }
  // A road goes on from a way in.
  const float past_town = own.roads().empty() ? kPastTown : 10.0f;
  const Town& town = terrain.shape().town;
  const float lane = town.way_in / 2.0f;
  // Up to the stones, where the blades that would come through them stay
  // short.
  const bool stone = own.town().has_stone_wall();
  Around(middle_.x, middle_.z, town.Farthest() + past_town,
         [&](Spot& spot, float x, float z) {
           const LocalPlace at = terrain.Local(x, z);
           const float out = std::hypot(at.x, at.z);
           const float past = (out - terrain.TownEdge(x, z)) * town.Square(at);
           if (past < 0.0f) {
             const float by_wall = Ramp(past, -kWallGrass, -1.0f);
             spot.cover *= 0.7f * by_wall;
             spot.vigor *= 0.7f;
             spot.tall = 0.0f;
           } else {
             spot.tall *= Ramp(past, 2.0f, 6.0f);
           }
           const float free =
               past < 0.0f ? -town.wall_in - past : past - town.wall_out;
           if (free < (stone ? 0.0f : 0.2f)) {
             spot.cover = 0.0f;
           }
           if (stone && std::min(std::abs(at.x), std::abs(at.z)) > lane) {
             spot.wood = std::clamp(free, 0.0f, spot.wood);
           }
           // Trodden along the ways in, less the further out.
           const float off = std::min(std::abs(at.x), std::abs(at.z)) +
                             0.6f * Ragged(x, z, 4.0f);
           const float trodden =
               (1.0f - Ramp(off, 0.5f * lane, lane + 1.0f)) *
               (1.0f - Ramp(past, 0.4f * past_town, past_town));
           spot.cover *= 1.0f - 0.92f * trodden;
           spot.vigor *= 1.0f - 0.5f * trodden;
           spot.tall *= 1.0f - Ramp(trodden, 0.0f, 0.4f);
         });
}

void Meadow::Tally(const Terrain& terrain) {
  const int squares = static_cast<int>(kTile / kCell);
  const int corners = static_cast<int>(kTile / Terrain::kCell);
  for (int j = 0; j < tiles_; ++j) {
    for (int i = 0; i < tiles_; ++i) {
      Tile& tile = map_[j * tiles_ + i];
      // One square more all round, since a blade goes by the squares beside it.
      for (int down = std::max(j * squares - 1, 0);
           down <= std::min((j + 1) * squares, side_ - 1); ++down) {
        for (int across = std::max(i * squares - 1, 0);
             across <= std::min((i + 1) * squares, side_ - 1); ++across) {
          const Spot& spot = spots_[down * side_ + across];
          tile.cover = std::max(tile.cover, spot.cover);
          tile.tall = std::max(tile.tall, spot.tall);
        }
      }
      tile.lowest = tile.highest = terrain.Corner(i * corners, j * corners);
      for (int down = 0; down <= corners; ++down) {
        for (int across = 0; across <= corners; ++across) {
          const float height =
              terrain.Corner(std::min(i * corners + across, terrain.cells()),
                             std::min(j * corners + down, terrain.cells()));
          tile.lowest = std::min(tile.lowest, height);
          tile.highest = std::max(tile.highest, height);
        }
      }
    }
  }
}

Meadow::Spot Meadow::At(float x, float z) const {
  const float across = std::clamp((x - corner_.x) / kCell - 0.5f, 0.0f,
                                  static_cast<float>(side_ - 1));
  const float down = std::clamp((z - corner_.z) / kCell - 0.5f, 0.0f,
                                static_cast<float>(side_ - 1));
  const int i = static_cast<int>(across);
  const int j = static_cast<int>(down);
  const float u = across - static_cast<float>(i);
  const float v = down - static_cast<float>(j);
  const auto spot = [&](int right, int below) -> const Spot& {
    return spots_[std::min(j + below, side_ - 1) * side_ +
                  std::min(i + right, side_ - 1)];
  };
  const auto mix = [&](float Spot::*of) {
    return std::lerp(std::lerp(spot(0, 0).*of, spot(1, 0).*of, u),
                     std::lerp(spot(0, 1).*of, spot(1, 1).*of, u), v);
  };
  return {.cover = mix(&Spot::cover),
          .tall = mix(&Spot::tall),
          .vigor = mix(&Spot::vigor),
          .wood = mix(&Spot::wood)};
}

}  // namespace nanommo
