#ifndef NANOMMO_CLIENT_SCENERY_TREES_H_
#define NANOMMO_CLIENT_SCENERY_TREES_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The tree the seed grows, the same each time, in the look of a low-poly
/// autumn tree, a metre tall on y = 0, with a leaning trunk that flares over
/// its roots, forked, spreading or tall, with boughs that bend up and fork
/// into twigs, and flat-bottomed clouds of leaves on their ends. A giant's,
/// say, gets a thicker trunk and more boughs. A tree whose leaves would hang
/// into the camera's view of a player grows bigger and stands higher on a
/// bare trunk, which makes it taller than a metre, and its trunk as much
/// thicker.
std::vector<Face> GrowTree(uint32_t seed, float metres = kTreeHeight);

/// The seed of the tree planted there, from where it stands.
uint32_t TreeSeed(const Tree& tree);

/// Sizes the model, grown for `metres`, turns it, and stands it on the
/// ground.
Matrix TreeTransform(const Tree& tree, const Terrain& terrain, float metres);

/// Sizes the model, grown for `metres`, turns it by `yaw` radians round the
/// vertical, and stands it at the place, its trunk a little sunk.
Matrix TreeTransformAt(Vector3 foot, float yaw, float metres);

/// Adds a wild fir, filled in, where the tree stands, its numbers multiplied
/// by the tree's scale, standing on a longer bare trunk where its lowest
/// boughs would hang into the camera's view of a player, as a broad-leaved
/// tree's leaves do.
void AddWildFir(std::vector<Face>& faces, const world::Fir& fir,
                const Tree& tree, const Terrain& terrain);

/// Adds the faces, moved by the transform, with their colours multiplied by
/// the tint.
void AddFaces(Triangles& triangles, const std::vector<Face>& faces,
              const Matrix& transform, Color tint);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TREES_H_
