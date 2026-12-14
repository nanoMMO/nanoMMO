#ifndef NANOMMO_CLIENT_CAMPFIRES_H_
#define NANOMMO_CLIENT_CAMPFIRES_H_

#include <raylib.h>

#include <vector>

#include "client/atmosphere.h"
#include "client/cube.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

std::vector<Vector3> CampfireSpots(const Terrain& terrain, int land);

std::vector<Cube> CampfireCubes(const Terrain& terrain,
                                const std::vector<Vector3>& spots);

float Burning(float wetness);

float Crackle(const std::vector<Vector3>& spots, Vector3 at, float wetness);

void DrawCampfires(const std::vector<Vector3>& spots, const Terrain& terrain,
                   const Camera3D& camera, const Atmosphere& atmosphere,
                   const protocol::Sky& sky, float wetness, float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_CAMPFIRES_H_
