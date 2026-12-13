#ifndef NANOMMO_CLIENT_TREES_H_
#define NANOMMO_CLIENT_TREES_H_

#include <raylib.h>

#include <cstdint>
#include <vector>

#include "client/triangles.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// In metres, before each tree's own scale.
constexpr float kTreeHeight = 5.0f;

struct Face {
  Vector3 a;
  Vector3 b;
  Vector3 c;
  Color color;
};

/// A tree grown from the seed, in the look of the model the trees once were,
/// with a trunk that leans, two or three branches with an elbow each, and
/// clumps of leaves on them, standing on y = 0 and a metre tall. One to be
/// drawn taller than the usual metres, a giant's say, has a thicker trunk and
/// more branches. A seed grows the same tree each time.
std::vector<Face> GrowTree(uint32_t seed, float metres = kTreeHeight);

/// The seed of the tree planted there, from where it stands.
uint32_t TreeSeed(const Tree& tree);

/// Sizes the model, turns it, and stands it on the ground.
Matrix TreeTransform(const Tree& tree, const Terrain& terrain);

/// Adds the faces, moved by the transform, with their colours multiplied by
/// the tint.
void AddFaces(Triangles& triangles, const std::vector<Face>& faces,
              const Matrix& transform, Color tint);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_TREES_H_
