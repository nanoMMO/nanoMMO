#ifndef NANOMMO_COMMON_CONTENT_WORLD_H_
#define NANOMMO_COMMON_CONTENT_WORLD_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A game day in milliseconds of the wall clock.
inline constexpr int64_t kDayMs = 40 * 60 * 1000;

absl::StatusOr<world::World> ParseWorld(std::string_view text);

/// For tests and tools that read no other content. Calls UseWorld.
absl::StatusOr<world::World> ReadWorld(const std::string& folder);

/// Fills Lands(), Gates() and BiomeOf from a world that ParseWorld passed.
void UseWorld(const world::World& world);

/// By its place in Lands(), or an empty one for a place that isn't a land.
const world::Biome& BiomeOf(int land);

/// The land's place, or -1.
int BattleLandOf(const world::World& world);

/// The land's entry over the defaults.
world::Land LandOf(const world::World& world, int land);

IslandShape ShapeOf(const world::World& world, int land);

/// A round island without a lake, wood or town, for tests.
IslandShape PlainShape(const world::World& world);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_WORLD_H_
