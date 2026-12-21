#ifndef NANOMMO_CLIENT_SCENERY_CHUNKS_H_
#define NANOMMO_CLIENT_SCENERY_CHUNKS_H_

#include <optional>
#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/trees.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// In cells along a side, or 32 m.
constexpr int kChunkCells = 16;

/// A square of the terrain with what stands on it in one mesh, for one draw.
struct Chunk {
  Model model;
  BoundingBox box;
  std::optional<Model> marks;
};

/// The land's chunks, with what its entry in the world file puts on it.
std::vector<Chunk> LoadChunks(const Terrain& terrain, const Look& look,
                              const world::Land& own, int land, Shader shader);

void UnloadChunks(std::vector<Chunk>& chunks);

bool InSight(const BoundingBox& box, Vector3 eye, const Matrix& view_projection,
             float farthest);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CHUNKS_H_
