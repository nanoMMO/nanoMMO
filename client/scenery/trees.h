#ifndef NANOMMO_CLIENT_SCENERY_TREES_H_
#define NANOMMO_CLIENT_SCENERY_TREES_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The same for the same seed, a meter tall or taller, on y = 0.
std::vector<Face> GrowTree(uint32_t seed, float metres = kTreeHeight);

uint32_t TreeSeed(const Tree& tree);

/// `metres` is the height the model was grown for.
Matrix TreeTransform(const Tree& tree, const Terrain& terrain, float metres);

/// The yaw is in radians, and the trunk sinks a little.
Matrix TreeTransformAt(Vector3 foot, float yaw, float metres);

void AddWildFir(std::vector<Face>& faces, const world::Fir& fir,
                const Tree& tree, const Terrain& terrain);

void AddFaces(Triangles& triangles, const std::vector<Face>& faces,
              const Matrix& transform, Color tint);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TREES_H_
