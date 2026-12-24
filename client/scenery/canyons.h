#ifndef NANOMMO_CLIENT_SCENERY_CANYONS_H_
#define NANOMMO_CLIENT_SCENERY_CANYONS_H_

#include <vector>

#include <raylib.h>

#include "client/render/camera.h"
#include "client/render/triangles.h"
#include "client/scenery/buildings.h"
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

/// Middle and half width of a gap in the wall of a court, in radians clockwise
/// from north.
struct Gateway {
  float middle = 0.0f;
  float half = 0.0f;
};

/// The ways into a court.
std::vector<Gateway> GatewaysOf(const Terrain& terrain,
                                const world::Canyons::Court& court);

/// The height to draw the ground at. The slope of the rock would stick out
/// between the columns, whose first row starts at its foot.
///
/// ```
///            | | |_____  drawn, from kHides on
///      /-----| | |
///     /      | | |
///   _/_______|_|_|       the slope that stops a walker
///    0       columns
/// ```
float UnderColumns(const Terrain& terrain, float x, float z, float height);

/// The ground between and behind the columns, in their colors.
Color BesideColumns(const Terrain& terrain, const world::Canyons& canyons,
                    float x, float z, Color ground);

/// Of the courts with an emblem, the bases of the factions. A wall with
/// battlements, an arch over each gateway and the emblem in the floor.
std::vector<CanyonPiece> Strongholds(const Terrain& terrain,
                                     const world::Canyons& canyons);

/// Their walls and the posts of their arches, for the camera.
std::vector<Bulk> StrongholdBulks(const Terrain& terrain,
                                  const world::Canyons& canyons);

/// Their flags, one in each arch and some along the wall.
std::vector<Mover> StrongholdFlags(const Terrain& terrain,
                                   const world::Canyons& canyons);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CANYONS_H_
