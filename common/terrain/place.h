#ifndef NANOMMO_COMMON_TERRAIN_PLACE_H_
#define NANOMMO_COMMON_TERRAIN_PLACE_H_

#include "common/terrain/coordinate.h"

namespace nanommo {

/// Meters in the world, +x east, +z south.
struct Place {
  float x = 0.0f;
  float z = 0.0f;
};

/// Meters from the middle of a land, where its noise is sampled and where its
/// content lies. See Terrain::InWorld() and Terrain::Local().
struct LocalPlace {
  float x = 0.0f;
  float z = 0.0f;
};

/// Rounds to millimeters.
constexpr Position PositionOf(Place place) {
  return {.x = place.x, .z = place.z};
}

constexpr Place PlaceOf(Position at) {
  return {.x = at.x.metres(), .z = at.z.metres()};
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_PLACE_H_
