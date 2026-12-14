#ifndef NANOMMO_COMMON_CONTENT_WORLD_H_
#define NANOMMO_COMMON_CONTENT_WORLD_H_

#include <string>
#include <string_view>

#include "absl/status/statusor.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The lands' islands in text format, or what's wrong, such as an entry for a
/// land that isn't in kLands or two for one land, a size below zero, a town
/// whose wall runs into its lake or across one of its gates, or a campfire in
/// a lake or outside its town.
absl::StatusOr<world::World> ParseWorld(std::string_view text);

/// The world file in the content folder, for tests and tools that build
/// islands and read no other content.
absl::StatusOr<world::World> ReadWorld(const std::string& folder);

/// The land's entry, by its place in kLands, with the defaults in each part
/// it leaves out, or the defaults alone for a land without an entry.
world::Land LandOf(const world::World& world, int land);

/// What the land's island is like, for its Terrain.
IslandShape ShapeOf(const world::World& world, int land);

/// A round island, with the defaults' trees and rocks, and none of a land's
/// own shape, lake, wood or town, which the tests build.
IslandShape PlainShape(const world::World& world);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_WORLD_H_
