#ifndef NANOMMO_CLIENT_SCENERY_CHUNKS_H_
#define NANOMMO_CLIENT_SCENERY_CHUNKS_H_

#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/buildings.h"
#include "client/scenery/carpentry.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/lamplight.h"
#include "client/scenery/trees.h"
#include "client/scenery/undergrowth.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// In cells along a side, or 32 m.
constexpr int kChunkCells = 16;

/// A square of the terrain with what stands on it in one mesh, for one draw.
struct Chunk {
  /// Where a model has a part of a tree or of a building, in triangles.
  struct Stand {
    int first = 0;
    int count = 0;
    BoundingBox box;
    bool built = false;
    /// Has places on limbs, for bark.vert.
    bool bark = false;
  };
  /// What FarLand keeps of a tree or a boulder.
  struct Sketch {
    /// Leaves without a trunk, or a whole boulder.
    std::vector<Face> faces;
    Vector3 foot{};
    /// Radius of the trunk. 0 without one.
    float girth = 0.0f;
    Color bark = BROWN;
  };
  Model model;
  /// How many triangles at the front are bark, for bark.vert.
  int bark = 0;
  BoundingBox box;
  /// Empty in a land without floating islands.
  std::vector<Sketch> sketches;
  /// Has buildings, a wall or a landmark on it.
  bool built = false;
  /// In the order that the model has them.
  std::vector<Stand> stands;
  std::optional<Model> marks;
  /// Of its buildings, what's too small to cast a shadow.
  std::optional<Model> trim;
  std::vector<Stand> trims;
  /// And what's too small to show from afar, in squares kPatch meters across.
  struct Patch {
    Model model;
    BoundingBox box;
    std::vector<Stand> stands;
  };
  std::vector<Patch> fine;
  /// One each, to leave out of the player's way.
  std::vector<Patch> signs;
};

/// The land's chunks, with what its entry in the world file puts on it.
std::vector<Chunk> LoadChunks(const Terrain& terrain, const Look& look,
                              const GroundPaint& paint, const world::Land& own,
                              int land, const world::Biome& biome,
                              std::span<const Planted> plants,
                              const std::vector<Placed>& placed,
                              const std::vector<Raised>& town,
                              const Lamplight& lamplight, Shader shader);

void UnloadChunks(std::vector<Chunk>& chunks);

bool InSight(const BoundingBox& box, Vector3 eye, const Matrix& view_projection,
             float farthest);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CHUNKS_H_
