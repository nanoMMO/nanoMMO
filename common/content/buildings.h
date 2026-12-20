#ifndef NANOMMO_COMMON_CONTENT_BUILDINGS_H_
#define NANOMMO_COMMON_CONTENT_BUILDINGS_H_

#include <string>
#include <vector>

#include "absl/status/status.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The building with the defaults in each part of its kind that it leaves out,
/// which the client draws and the terrain walks round.
world::Building Filled(const world::Building& building);

/// The stone wall with the defaults in each part that it leaves out.
world::StoneWall Filled(const world::StoneWall& wall);

/// The ground a building with its defaults filled in stands on, for the
/// terrain, which is round for a tower, a well and a windmill, square for a
/// house and a stall, and the two towers of a gatehouse, with the passage
/// between them left open. A gatehouse at a way in takes the way's width, from
/// the town, for its passage.
std::vector<Footprint> FootprintsOf(const world::Building& filled,
                                    const world::Town& town);

/// How far either side of the middle of a way in, from 0 for the north one
/// clockwise to 3 for the west, the town's wall stops, which is at the way's
/// edge, or inside the towers of a gatehouse that stands at the way.
float WallStops(const world::Town& town, int way);

/// Where the building stands, such as "a house at 8, 9" or "a gatehouse at
/// its east way in", for messages.
std::string Described(const world::Building& building);

/// What's wrong with a land's stone wall and buildings, with the defaults
/// filled in, such as a building of no kind, a size of 0, a count outside what
/// its kind can draw, a roof steeper or flatter than a house's can be, a
/// building in a land without a town or past its wall at its nearest, one
/// standing in another, over the middle, where players start, on a gate's ring
/// or where players arrive from it, or on a campfire, or two gatehouses at one
/// way in.
absl::Status CheckBuildings(const world::Land& land);

/// Whether one of the town's buildings stands within `room` metres of the
/// place, a gatehouse at a way in anywhere from the wall's nearest to its
/// furthest along the way, as a seed can put it.
bool NearABuilding(const world::Town& town, float x, float z, float room);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_BUILDINGS_H_
