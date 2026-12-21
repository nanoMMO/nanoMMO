#ifndef NANOMMO_COMMON_CONTENT_BUILDINGS_H_
#define NANOMMO_COMMON_CONTENT_BUILDINGS_H_

#include <string>
#include <vector>

#include "absl/status/status.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The building with the defaults in the parts of its kind that it leaves out.
world::Building Filled(const world::Building& building);

world::StoneWall Filled(const world::StoneWall& wall);

/// The ground a filled building blocks, with a gatehouse's passage left open.
std::vector<Footprint> FootprintsOf(const world::Building& filled,
                                    const world::Town& town);

/// How far the wall stops from the middle of a way, from 0 (north) clockwise.
float WallStops(const world::Town& town, int way);

std::string Described(const world::Building& building);

absl::Status CheckBuildings(const world::Land& land);

/// Within `room` meters of the place.
bool NearABuilding(const world::Town& town, float x, float z, float room);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_BUILDINGS_H_
