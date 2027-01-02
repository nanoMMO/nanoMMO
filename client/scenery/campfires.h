#ifndef NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_
#define NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_

#include <vector>

#include <raylib.h>

#include "client/render/cube.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/flames.h"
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

/// Empty in the rain.
std::vector<Flame> CampfireFlames(const std::vector<Vector3>& spots,
                                  float wetness, float clock);

/// Before the flames, which stand in front of it.
void DrawCampfireSmoke(const std::vector<Vector3>& spots,
                       const Camera3D& camera, const Atmosphere& atmosphere,
                       const protocol::Sky& sky, float wetness, float clock);

/// The place of the pot, and the color of the smoke.
struct Chimney {
  Vector3 at{};
  Color smoke = GRAY;
};

void DrawChimneys(const std::vector<Chimney>& chimneys, const Camera3D& camera,
                  const Atmosphere& atmosphere, const protocol::Sky& sky,
                  float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_
