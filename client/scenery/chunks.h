#ifndef NANOMMO_CLIENT_SCENERY_CHUNKS_H_
#define NANOMMO_CLIENT_SCENERY_CHUNKS_H_

#include <raylib.h>

#include <optional>
#include <vector>

#include "client/scenery/atmosphere.h"
#include "client/scenery/trees.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// In cells along each side: 32 metres.
constexpr int kChunkCells = 16;

/// A square of the terrain, its ground and its trees in one mesh, so that
/// one draw draws all of it.
struct Chunk {
  Model model;
  BoundingBox box;
  /// The bare earth where things meet the ground, drawn over it after all
  /// the chunks, if there's any in it.
  std::optional<Model> marks;
};

/// The land's chunks, with what its entry in the world file puts on it, such
/// as its campfires, its wall and the colours of its stones.
std::vector<Chunk> LoadChunks(const Terrain& terrain, const Look& look,
                              const world::Land& own, int land, Shader shader);

void UnloadChunks(std::vector<Chunk>& chunks);

/// Whether any of the box is closer to the eye than the farthest we see, and
/// inside the view: past none of its six sides.
bool InSight(const BoundingBox& box, Vector3 eye, const Matrix& view_projection,
             float farthest);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CHUNKS_H_
