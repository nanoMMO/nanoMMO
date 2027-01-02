#include "client/scenery/survey.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/scenery/campfires.h"
#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/worn_floor.h"
#include "client/scenery/paving.h"
#include "client/scenery/roads.h"
#include "common/content/plowed_fields.h"
#include "common/terrain/lands.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// In meters.
constexpr float kGateRoom = 6.0f;
constexpr float kFireRoom = 2.2f;
constexpr float kPostRoom = 0.6f;
constexpr float kBuildingRoom = 0.7f;
constexpr float kWallRoom = 1.5f;
constexpr float kRagged = 0.5f;
constexpr float kByASeam = 8.0f;

}  // namespace

template <typename Visit>
void Survey::Around(float x, float z, float reach, const Visit& visit) {
  const auto square = [this](float past) {
    return std::clamp(static_cast<int>(std::floor(past)), 0, side_ - 1);
  };
  const int bottom = square(z + reach - corner_.z);
  const int right = square(x + reach - corner_.x);
  for (int j = square(z - reach - corner_.z); j <= bottom; ++j) {
    for (int i = square(x - reach - corner_.x); i <= right; ++i) {
      const float px = corner_.x + static_cast<float>(i) + 0.5f;
      const float pz = corner_.z + static_cast<float>(j) + 0.5f;
      const float away = std::hypot(px - x, pz - z);
      if (away <= reach) {
        visit(static_cast<std::size_t>(j) * side_ + i, px, pz, away);
      }
    }
  }
}

bool Survey::Nearer(uint8_t& kept, float meters) {
  const auto parts = static_cast<uint8_t>(
      std::clamp((meters - kLeast) * kParts, 0.0f, 255.0f));
  if (parts >= kept) {
    return false;
  }
  kept = parts;
  return true;
}

void Survey::Take(float x, float z, float reach) {
  // Half a square's diagonal, for what stands in its corner.
  Around(x, z, reach + 0.71f,
         [this](std::size_t k, float, float, float) { taken_[k] = 1; });
}

Survey::Survey(const Terrain& terrain, const world::Land& own, int land,
               const Borderland& borderland)
    : corner_(terrain.corner()),
      side_(static_cast<int>(2.0f * terrain.half_size())) {
  const std::size_t squares = static_cast<std::size_t>(side_) * side_;
  const auto far = static_cast<uint8_t>((kFar - kLeast) * kParts);
  taken_.assign(squares, 0);
  tree_.assign(squares, far);
  road_.assign(squares, far);
  water_.assign(squares, far);
  earth_.assign(squares, 0);

  for (const Tree& tree : terrain.trees()) {
    const float bark = Terrain::TrunkReach(tree) - Terrain::kTrunk / 2.0f;
    Take(tree.x, tree.z, bark);
    Around(tree.x, tree.z, bark + kFar,
           [&](std::size_t k, float, float z, float away) {
             Nearer(
                 tree_[k],
                 away - bark + kFar * (1.0f - FromSeams(terrain, z, kByASeam)));
           });
  }
  for (const Rock& rock : terrain.rocks()) {
    Take(rock.x, rock.z, 0.5f * rock.size);
  }
  if (terrain.hovering()) {
    for (std::size_t k = 0; k < squares; ++k) {
      const std::size_t column = k % side_;
      const std::size_t row = k / side_;
      const float x = corner_.x + static_cast<float>(column) + 0.5f;
      const float z = corner_.z + static_cast<float>(row) + 0.5f;
      const auto ground = [&](float right, float down) {
        return terrain.HasGround(x + right, z + down);
      };
      taken_[k] = taken_[k] != 0 || !ground(-1.0f, -1.0f) ||
                  !ground(1.0f, -1.0f) || !ground(-1.0f, 1.0f) ||
                  !ground(1.0f, 1.0f);
    }
  }
  for (const Gate& gate : Gates()) {
    if (gate.land == land) {
      Take(gate.place.x, gate.place.z, kGateRoom);
    }
  }
  for (const Vector3& fire : CampfireSpots(terrain, own.town())) {
    Take(fire.x, fire.z, kFireRoom);
  }
  for (const Lantern& lantern : RoadLanterns(terrain, own)) {
    Take(lantern.foot.x, lantern.foot.z, kPostRoom);
  }
  for (const Terminal& terminal : terrain.shape().terminals) {
    Take(terminal.x, terminal.z, Terminal::kReach);
  }
  for (const Footprint& footprint : terrain.footprints()) {
    Take(footprint.x, footprint.z,
         kBuildingRoom + (footprint.round ? footprint.half_x
                                          : std::hypot(footprint.half_x,
                                                       footprint.half_z)));
  }
  for (const world::PlowedField& field : own.plowed_fields()) {
    const FieldPlan plan(field);
    const LandmarkGround ground = GroundOf(field);
    Around(ground.x, ground.z, ground.reach,
           [&](std::size_t k, float x, float z, float) {
             if (plan.Outside(x, z) < 0.5f) {
               taken_[k] = 1;
             }
           });
  }
  for (const Fall& fall : terrain.shape().falls) {
    Around(fall.x, fall.z, fall.back() + fall.width,
           [&](std::size_t k, float x, float z, float) {
             const auto [out, right] = fall.Out(x, z);
             if (out < 3.0f && std::abs(right) < fall.width / 2.0f + 1.5f) {
               taken_[k] = 1;
             }
           });
  }
  for (const Bridge& bridge : terrain.bridges()) {
    constexpr float kBeside = 0.8f;
    const auto [x, z] = bridge.At(bridge.length() / 2.0f, 0.0f);
    Around(x, z, bridge.length() / 2.0f + 2.0f,
           [&](std::size_t k, float at_x, float at_z, float) {
             if (bridge.Away(at_x, at_z, 0.0f) < kBeside) {
               taken_[k] = 1;
             }
           });
  }
  if (terrain.town() > 0.0f) {
    const Town& town = terrain.shape().town;
    const float reach = town.Farthest() + kWallRoom;
    const auto [middle_x, middle_z] = terrain.middle();
    Around(middle_x, middle_z, reach + 1.0f,
           [&](std::size_t k, float x, float z, float away) {
             if (away < terrain.TownEdge(x, z) + town.wall_out + kWallRoom) {
               taken_[k] = 1;
             }
           });
  }

  const Paved paved(own);
  for (const Paved::Round& square : paved.squares()) {
    Take(square.at.x, square.at.y, square.radius);
  }
  for (const Paved::Way& lane : paved.lanes()) {
    for (std::size_t k = 1; k < lane.route.size(); ++k) {
      const Vector2 from = lane.route[k - 1];
      const Vector2 to = lane.route[k];
      const int steps = 1 + static_cast<int>(Vector2Distance(from, to));
      for (int step = 0; step <= steps; ++step) {
        const Vector2 at = Vector2Lerp(
            from, to, static_cast<float>(step) / static_cast<float>(steps));
        Take(at.x, at.y, lane.half);
      }
    }
  }

  if (own.castle().buried()) {
    TakeRooms(own.castle(), terrain.middle());
  } else if (own.has_castle()) {
    const Courts courts(own.castle());
    const Crag& crag = terrain.shape().crag;
    // About the middle of the shore that rises out of the lake round it.
    const float shore = crag.cliff + crag.lake + crag.shore / 2.0f;
    Around(crag.x, crag.z, std::hypot(crag.half_x, crag.half_z) + shore + kFar,
           [&](std::size_t k, float x, float z, float) {
             const float out = terrain.FromCrag(x, z);
             Nearer(water_[k], out - shore);
             // By a square's middle, so its corners may be nearer.
             if (out < 0.71f || !courts.Grass(x, z) ||
                 courts.Built(x, z, -kWallRoom)) {
               taken_[k] = 1;
             }
           });
  }

  const Lake& lake = terrain.shape().lake;
  if (lake.across > 0.0f) {
    const auto [x, z] = terrain.InWorld(LakeMiddle(terrain.seed(), lake));
    const float shore = lake.across / 2.0f;
    Around(x, z, shore + kFar, [&](std::size_t k, float, float, float away) {
      Nearer(water_[k], away - shore);
    });
  }
  for (const Channel& channel : terrain.shape().channels) {
    world::Road bed;
    for (const Place& place : channel.route) {
      world::Place& through = *bed.add_through();
      through.set_x(place.x);
      through.set_z(place.z);
    }
    if (bed.through_size() < 2) {
      continue;
    }
    const float half = std::max(channel.narrowest, channel.widest);
    const std::vector<RoadStep> path = RoadPath(bed);
    for (std::size_t s = 0; s < path.size(); s += 2) {
      Around(path[s].at.x, path[s].at.y, half + kFar,
             [&](std::size_t k, float, float, float away) {
               Nearer(water_[k], away - half);
               if (terrain.hovering() && away < half + 0.7f) {
                 taken_[k] = 1;
               }
             });
    }
  }

  const auto rough = [](const NoiseOrigin& origin, float x, float z) {
    const LocalPlace at = origin.Local(x, z);
    return Fractal(origin.seed + 5501, at.x / 3.0f, at.z / 3.0f, 2);
  };
  for (const world::PlowedField& field : own.plowed_fields()) {
    const FieldPlan plan(field);
    const LandmarkGround ground = GroundOf(field);
    Around(ground.x, ground.z, ground.reach + kFar,
           [&](std::size_t k, float x, float z, float) {
             const float ragged = rough(OriginOf(terrain), x, z);
             if (Nearer(road_[k], plan.FromFurrows(x, z) + ragged)) {
               earth_[k] = field.soil();
             }
           });
  }
  for (const world::Road& road : own.roads()) {
    const float half = road.width() / 2.0f;
    for (const RoadStep& step : RoadPath(road)) {
      Around(step.at.x, step.at.y, half + kFar,
             [&](std::size_t k, float x, float z, float away) {
               float ragged = rough(OriginOf(terrain), x, z);
               for (const Borderland::Neighbor& next : borderland.neighbors()) {
                 const float share = borderland.Share(next, x, z);
                 if (share > 0.0f) {
                   ragged = std::lerp(ragged, rough(next.origin, x, z), share);
                 }
               }
               const float edge = half + kRagged * ragged;
               if (Nearer(road_[k], away - edge)) {
                 earth_[k] = road.earth();
               }
               if (away < half + 0.4f) {
                 taken_[k] = 1;
               }
             });
    }
  }
}

void Survey::TakeRooms(const castle::Castle& castle, Place middle) {
  // Meters from the walls of a cave, from a doorway, and from a fitting.
  constexpr float kWalls = 1.1f;
  constexpr float kDoors = 2.6f;
  constexpr float kFittings = 1.3f;
  const auto side = static_cast<std::size_t>(side_);
  const auto grows = [&](const castle::Wing& wing, float x, float z) {
    const float from_wall = std::min({x - wing.in().x0(), wing.in().x1() - x,
                                      z - wing.in().z0(), wing.in().z1() - z}) -
                            wing.wall();
    return wing.wild()
               ? from_wall > kWalls
               : from_wall > 0.4f && from_wall < 1.6f &&
                     FlagsGone(castle.x() - middle.x + x,
                               castle.z() - middle.z + z, from_wall) &&
                     std::ranges::none_of(
                         castle.fittings(), [&](const auto& fitting) {
                           return std::hypot(fitting.x() - x, fitting.z() - z) <
                                  kFittings;
                         });
  };
  for (std::size_t k = 0; k < taken_.size(); ++k) {
    const auto [row, column] = std::pair(k / side, k % side);
    const float x = corner_.x + static_cast<float>(column) + 0.5f - castle.x();
    const float z = corner_.z + static_cast<float>(row) + 0.5f - castle.z();
    if (std::ranges::none_of(
            castle.wings(),
            [&](const castle::Wing& wing) { return grows(wing, x, z); }) ||
        std::ranges::any_of(castle.doors(), [&](const castle::Door& door) {
          return std::hypot(door.x() - x, door.z() - z) < kDoors;
        })) {
      taken_[k] = 1;
    }
  }
}

void Survey::Add(std::span<const Brook> brooks) {
  constexpr float kBank = 0.45f;
  for (const Brook& brook : brooks) {
    const Brook::Pool& pool = brook.pool;
    Around(pool.at.x, pool.at.z, pool.radius + kFar,
           [&](std::size_t k, float, float, float away) {
             Nearer(water_[k], away - pool.radius);
             if (away < pool.radius + kBank) {
               taken_[k] = 1;
             }
           });
    for (const Brook::Step& step : brook.steps) {
      const float half = std::max(step.left, step.right);
      Around(step.at.x, step.at.z, half + kFar,
             [&](std::size_t k, float x, float z, float away) {
               Nearer(water_[k], away - half);
               if (away < half + kBank && brook.Away(x, z, 1.0f) < kBank) {
                 taken_[k] = 1;
               }
             });
    }
  }
}

}  // namespace nanommo
