#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_CAVE_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_CAVE_H_

#include <cstdint>
#include <span>

#include <raylib.h>

#include "client/scenery/castle/parts.h"

namespace nanommo {

/// A room whose walls and ceiling are rock, in meters. The floor is level.
struct CaveShape {
  Rectangle room{};
  float floor = 0.0f;
  /// Of the ceiling at the walls and in the middle.
  float spring = 0.0f;
  float crown = 0.0f;
  /// By x and z, kept clear of boulders.
  std::span<const Vector2> doors;
};

/// Boulders along the walls, a rough ceiling, stalactites and rubble.
void AddCave(Works& works, const Quarry& quarry, const CaveShape& shape,
             uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_CAVE_H_
