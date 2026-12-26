#ifndef NANOMMO_COMMON_CONTENT_WORLD_H_
#define NANOMMO_COMMON_CONTENT_WORLD_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Length of a game day in real time. Milliseconds.
inline constexpr int64_t kDayMs = 40 * 60 * 1000;

absl::StatusOr<world::World> ParseWorld(std::string_view text);

/// For tests and tools that need the world alone. Calls UseWorld().
absl::StatusOr<world::World> ReadWorld(const std::string& folder);

/// Sets Lands(), Gates() and BiomeOf(). Takes a world from ParseWorld().
void UseWorld(const world::World& world);

/// `land` is an index into Lands(). Out of range gives an empty biome.
const world::Biome& BiomeOf(int land);

/// Index into World.lands, or -1.
int BattleLandOf(const world::World& world);

/// The land merged over World.defaults, with its places as LocalPlace.
world::Land LandOf(const world::World& world, int land);

/// What LandOf() gave, with its places in the world around a Terrain::middle().
world::Land LandAt(world::Land land, Place middle);

IslandShape ShapeOf(const world::World& world, int land);

/// Round island without a lake, old wood or town, for tests.
IslandShape PlainShape(const world::World& world);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_WORLD_H_
