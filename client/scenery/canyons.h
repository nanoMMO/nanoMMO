#ifndef NANOMMO_CLIENT_SCENERY_CANYONS_H_
#define NANOMMO_CLIENT_SCENERY_CANYONS_H_

#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Alpha of volcanic glass, which mirrors the sky and the sun.
inline constexpr unsigned char kGlass = 247;

/// What stands on one spot, for the chunk under it.
struct CanyonPiece {
  Vector3 at{};
  std::vector<Face> faces;
};

/// Six-sided columns of glass over the walls of the canyons and the edge of
/// their plateau.
///
/// ```
///            _      ||
///    _      | |_||__||     kDeep, the last that show from the floor
///   | |_  _ | | || |
///   | | || || | || |
///   | | || || | || |
///   |_| ||_||_|_||_|__ . __ floor, with stubs at the foot of the wall
/// ```
std::vector<CanyonPiece> CanyonColumns(const Terrain& terrain,
                                       const world::Canyons& canyons);

/// Six-sided plates of the same glass in the floor, which close up at the foot
/// of the walls and thin out toward the middle. The bases have none.
std::vector<CanyonPiece> CanyonPlates(const Terrain& terrain,
                                      const world::Canyons& canyons);

/// The height to draw the ground at. The slope of the rock would stick out
/// between the columns, whose first row starts at the foot of the slope.
///
/// ```
///            | | |_____  drawn, from kHides on
///      /-----| | |
///     /      | | |
///   _/_______|_|_|       the slope that stops a walker
///    0       columns
/// ```
///
/// Under a fort, whose cobbles are as high as the floor, it is a bit lower.
float UnderColumns(const Terrain& terrain, float x, float z, float height);

/// The ground between and behind the columns, in their colors.
Color BesideColumns(const Terrain& terrain, const world::Canyons& canyons,
                    float x, float z, Color ground);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CANYONS_H_
