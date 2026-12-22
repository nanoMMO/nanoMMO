#ifndef NANOMMO_COMMON_CONTENT_BUILDINGS_H_
#define NANOMMO_COMMON_CONTENT_BUILDINGS_H_

#include <cstdint>
#include <string>
#include <vector>

#include "absl/status/status.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The building with the defaults in the parts of its kind that it leaves out.
world::Building Filled(const world::Building& building);

world::StoneWall Filled(const world::StoneWall& wall);

/// What a building's quirks roll from.
uint32_t QuirksOf(const world::Building& filled);

/// What stands out of a filled house's front, in meters across from its middle
/// and out from its wall.
struct HouseFront {
  static constexpr float kDoor = 1.1f;
  static constexpr float kStoop = 1.5f;
  static constexpr float kStoopOut = 0.66f;
  static constexpr float kBayOut = 0.5f;

  /// The door's middle, for a house without a passage.
  float door = 0.0f;
  /// The shop window's middle and width, or a width of 0 for none.
  float bay = 0.0f;
  float bay_width = 0.0f;
};

HouseFront FrontOf(const world::Building& filled);

/// Half as wide and as deep as a prop is, or a round one's radius with no
/// depth.
Place PropReach(const world::Prop& filled);

/// The ground a filled building blocks, with a passage through it left open.
std::vector<Footprint> FootprintsOf(const world::Building& filled,
                                    const world::Town& town);

/// How far the wall stops from the middle of a way, from 0 (north) clockwise.
float WallStops(const world::Town& town, int way);

std::string Described(const world::Building& building);

absl::Status CheckBuildings(const world::Land& land);

/// The town's cobbles, its strings of lights and its snow.
absl::Status CheckStreets(const world::Land& land);

/// Within `room` meters of the place.
bool NearABuilding(const world::Town& town, float x, float z, float room);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_BUILDINGS_H_
