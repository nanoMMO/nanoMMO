#ifndef NANOMMO_COMMON_CONTENT_WORLD_H_
#define NANOMMO_COMMON_CONTENT_WORLD_H_

#include <cstdint>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// From one midnight to the next, in milliseconds of the wall clock, which the
/// servers turn their days by and the clients count the moon's nights by.
inline constexpr int64_t kDayMs = 40 * 60 * 1000;

/// The world file in text format, or what's wrong, such as two lands with one
/// name, a gate without a gate back, a land whose biome isn't in the file, a
/// size below zero, a town whose wall runs into its lake or across one of its
/// gates, or a campfire in a lake or outside its town.
absl::StatusOr<world::World> ParseWorld(std::string_view text);

/// The world file in the content folder, for tests and tools that build
/// islands and read no other content, which it uses (UseWorld), as
/// ReadContent does.
absl::StatusOr<world::World> ReadWorld(const std::string& folder);

/// Puts the world's lands and gates in Lands() and Gates()
/// (common/terrain/lands.h), and their biomes in BiomeOf, for the code that
/// goes by a land's place. The world has to be one that ParseWorld passed.
void UseWorld(const world::World& world);

/// The biome of the land, by its place in Lands(), or an empty one for a place
/// that isn't a land.
const world::Biome& BiomeOf(int land);

/// Where the factions fight in this world, by the land's place, or -1.
int BattleLandOf(const world::World& world);

/// The land's entry, by its place in the file, with the defaults in each part
/// of its island it leaves out, or the defaults alone for a place that isn't
/// a land.
world::Land LandOf(const world::World& world, int land);

/// What the land's island is like, for its Terrain.
IslandShape ShapeOf(const world::World& world, int land);

/// A round island, with the defaults' trees and rocks, and none of a land's
/// own shape, lake, wood or town, which the tests build.
IslandShape PlainShape(const world::World& world);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_WORLD_H_
