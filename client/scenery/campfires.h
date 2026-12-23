#ifndef NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_
#define NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_

#include <vector>

#include <raylib.h>

#include "client/render/cube.h"
#include "client/scenery/atmosphere.h"
#include "common/content/world.pb.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Leaves out a fire that the seed's island puts in the water or in a tree.
std::vector<Vector3> CampfireSpots(const Terrain& terrain,
                                   const world::Town& town);

std::vector<Rock> CampfireStones(const std::vector<Vector3>& spots);

std::vector<Cube> CampfireCubes(const std::vector<Vector3>& spots);

float Burning(float wetness);

float Crackle(const std::vector<Vector3>& spots, Vector3 at, float wetness);

void DrawCampfires(const std::vector<Vector3>& spots, const Terrain& terrain,
                   const Camera3D& camera, const Atmosphere& atmosphere,
                   const protocol::Sky& sky, float wetness, float clock);

/// The place of its pot, and its smoke's color.
struct Chimney {
  Vector3 at{};
  Color smoke = GRAY;
};

void DrawChimneys(const std::vector<Chimney>& chimneys, const Camera3D& camera,
                  const Atmosphere& atmosphere, const protocol::Sky& sky,
                  float clock);

/// The place of its feet, and its height in meters. Blaze has the flames of one
/// set on fire by lava.
struct Ablaze {
  Vector3 at;
  float tall;
  bool by_lava = false;
};

void DrawAblaze(const std::vector<Ablaze>& ablaze, const Terrain& terrain,
                const Camera3D& camera, float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_
