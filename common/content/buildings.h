#ifndef NANOMMO_COMMON_CONTENT_BUILDINGS_H_
#define NANOMMO_COMMON_CONTENT_BUILDINGS_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "absl/status/status.h"

#include "common/content/world.pb.h"
#include "common/terrain/house_rooms.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Fills in the defaults of the building's kind.
world::Building Filled(const world::Building& building);

world::StoneWall Filled(const world::StoneWall& wall);

/// Random seed of the building's irregular details, by where it stands.
uint32_t QuirksOf(const world::Building& filled, LocalPlace at);

/// Features on the front of a house without a passage. Meters, x from the
/// middle and depth from the wall.
struct HouseFront {
  static constexpr float kDoor = 1.1f;
  static constexpr float kStoop = 1.5f;
  static constexpr float kStoopOut = 0.66f;
  static constexpr float kBayOut = 0.5f;
  /// Half width of the doorway, and heights of the foundations and of the
  /// floor on them over the ground.
  static constexpr float kOpening = 0.48f;
  static constexpr float kPlinth = 0.28f;
  static constexpr float kFloor = 0.3f;
  /// Of a room's ceiling under the floor above.
  static constexpr float kJoists = 0.14f;

  /// Center of the door.
  float door = 0.0f;
  /// Center and width of the shop window. Width 0 for none.
  float bay = 0.0f;
  float bay_width = 0.0f;
};

/// For the quirks of the house.
HouseFront FrontOf(const world::Building& filled, uint32_t quirks);

/// Height of the doorway at the jambs over the ground. The arch is above.
float DoorHigh(const world::House& filled);

/// The ground floor behind a house's door with the furniture, or nullopt for a
/// house with a passage and one that is too small or too low for a player
/// inside.
std::optional<HouseRoom> RoomOf(const world::Building& filled, uint32_t quirks);

/// For the quirks of a house that lies where the content has it.
std::optional<HouseRoom> RoomOf(const world::Building& filled);

/// Half extents, or the radius in x of a round prop, whose z is 0.
Place PropReach(const world::Prop& filled);

/// Meters from the ground to the top that carries a player, as drawn by
/// client/scenery/street.cc. 0 for one that's too tall.
float PropTop(const world::Prop& filled);

/// Upper bound in meters of the drawn height, without chimneys and pennants.
float TallOf(const world::Building& filled);

/// Collision shapes of a filled building, with the passage left open.
std::vector<Footprint> FootprintsOf(const world::Building& filled,
                                    const world::Town& town);

/// Half width of the wall's gap at a gate. way is 0 for north, then clockwise.
float WallStops(const world::Town& town, int way);

std::string Described(const world::Building& building);

absl::Status CheckBuildings(const world::Land& land);

/// Checks cobbles, light strings and snow.
absl::Status CheckStreets(const world::Land& land);

/// Whether the position is within `room` meters of a building.
bool NearABuilding(const world::Town& town, float x, float z, float room);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_BUILDINGS_H_
