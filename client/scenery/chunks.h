#ifndef NANOMMO_CLIENT_SCENERY_CHUNKS_H_
#define NANOMMO_CLIENT_SCENERY_CHUNKS_H_

#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/parting.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "client/scenery/brooks.h"
#include "client/scenery/buildings.h"
#include "client/scenery/carpentry.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/lamplight.h"
#include "client/scenery/leafage.h"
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
    /// The bark of a tree is kLeaves too.
    Parting::Of what = Parting::Of::kLeaves;
    /// Index into Scenery::trunks of the tree that it's the bark of, or -1.
    int trunk = -1;
    /// Index into Terrain::rooms() of its house, or -1, and the part of it.
    int room = -1;
    HousePart part = HousePart::kShell;
  };
  /// What FarLand keeps of a tree or a boulder.
  struct Sketch {
    /// Leaves without a trunk, or a whole boulder or bare tree.
    std::vector<Face> faces;
    Vector3 foot{};
    /// Radius of the trunk. 0 without one.
    float girth = 0.0f;
    Color bark = BROWN;
    /// Bare trees leave the ground under them as it is.
    bool shades = true;
  };
  Model model;
  /// How many triangles at the front are bark, for bark.vert.
  int bark = 0;
  BoundingBox box;
  /// Empty in a land without a FarLand.
  std::vector<Sketch> sketches;
  /// Has buildings, a wall or a landmark on it.
  bool built = false;
  /// In the order that the model has them.
  std::vector<Stand> stands;
  /// Columns of a canyon and walls on its rock, for RockCut.
  std::vector<Stand> rocks;
  /// Triangles on one face of a town's wall, for BehindWall().
  struct WallFace {
    int first = 0;
    int count = 0;
    Vector3 at{};
    Vector3 out{};
  };
  std::vector<WallFace> wall;
  std::optional<Model> marks;
  /// Of its buildings, what's too small to cast a shadow.
  std::optional<Model> trim;
  std::vector<Stand> trims;
  /// And what's too small to show from afar, in squares kPatch meters across.
  struct Patch {
    Model model;
    BoundingBox box;
    std::vector<Stand> stands;
    /// The rooms behind the windows, in triangles, and from `glass` on the
    /// panes in front.
    struct Rooms {
      Model model;
      BoundingBox box;
      std::vector<Stand> stands;
      int glass = 0;
    };
    std::optional<Rooms> rooms;
    /// Where Chunk::trim has the opaque panes that stand in for the rooms, as
    /// the first triangle and how many.
    std::pair<int, int> panes;
  };
  std::vector<Patch> fine;
  /// One each, to leave out of the player's way.
  struct Sign {
    Model model;
    BoundingBox box;
    int room = -1;
  };
  std::vector<Sign> signs;
};

struct Scenery {
  std::vector<Chunk> chunks;
  std::vector<Trunk> trunks;
  /// Of the trees, for Foliage.
  std::vector<Leafage> leafage;
};

/// The land's chunks, with what its entry in the world file puts on it.
/// `town` is freed piece by piece, as its faces go into the chunks. `kinds` are
/// those of `plants`, see PlantsOf(). `sketched` fills Chunk::sketches for a
/// FarLand.
Scenery LoadChunks(const Terrain& terrain, const Look& look,
                   const Borderland& borderland, const GroundPaint& paint,
                   const world::Land& own, int land, const Plants& kinds,
                   std::span<const Planted> plants,
                   const std::vector<Placed>& placed, std::vector<Raised> town,
                   std::span<const Brook> brooks, const Lamplight& lamplight,
                   Shader shader, bool sketched);

/// Frees the meshes' copies in RAM, which GroundMap and WindowLights() read.
void FreeCopies(std::vector<Chunk>& chunks);

void UnloadChunks(std::vector<Chunk>& chunks);

bool InSight(const BoundingBox& box, Vector3 eye, const Matrix& view_projection,
             float farthest);

/// What the camera follows, up to kFocusReach ahead of it. A target further off
/// brings it back to the camera, which it reaches at twice that. Vegetation
/// takes its detail from the closer of the two, or the plants round a player
/// would change as the camera turns.
inline constexpr float kFocusReach = 15.0f;
Vector3 FocusOf(const Camera3D& camera);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CHUNKS_H_
