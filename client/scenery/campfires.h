#ifndef NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_
#define NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_

#include <raylib.h>

#include <vector>

#include "client/render/cube.h"
#include "client/scenery/atmosphere.h"
#include "common/content/world.pb.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where the town's campfires burn, on the ground, from the world file,
/// leaving out any that a seed's island puts in the water or in a tree.
std::vector<Vector3> CampfireSpots(const Terrain& terrain,
                                   const world::Town& town);

/// The stones round each fire, six to eight, of their own sizes and turns,
/// unevenly round it, with a gap now and then, which the chunks grow as the
/// land's rocks.
std::vector<Rock> CampfireStones(const std::vector<Vector3>& spots);

/// The ash bed and the two logs of each fire.
std::vector<Cube> CampfireCubes(const std::vector<Vector3>& spots);

float Burning(float wetness);

float Crackle(const std::vector<Vector3>& spots, Vector3 at, float wetness);

void DrawCampfires(const std::vector<Vector3>& spots, const Terrain& terrain,
                   const Camera3D& camera, const Atmosphere& atmosphere,
                   const protocol::Sky& sky, float wetness, float clock);

/// A figure on fire: where its feet are, and how tall it stands, in metres.
struct Ablaze {
  Vector3 at;
  float tall;
};

/// Flames licking up each burning figure from its feet to over its head, in
/// the campfires' colours, with a glow on the ground under it.
void DrawAblaze(const std::vector<Ablaze>& ablaze, const Terrain& terrain,
                const Camera3D& camera, float clock);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CAMPFIRES_H_
