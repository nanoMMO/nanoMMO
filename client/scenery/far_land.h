#ifndef NANOMMO_CLIENT_SCENERY_FAR_LAND_H_
#define NANOMMO_CLIENT_SCENERY_FAR_LAND_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/chunks.h"
#include "client/scenery/ground.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Share of the view from above, [0, 1], for a height over the ground in
/// meters. 0 at the height of a player on the ground.
float AloftAt(float height);

/// Where a fog starts and is full in the view from above, in meters.
Vector2 FogAloft(Vector2 fog, float aloft);

/// The atmosphere of the view from above. The fog starts and ends further away
/// and the haze over the ground thins out.
Atmosphere AirAloft(Atmosphere atmosphere, float aloft);

/// Meshes of a land for what's far off and for the view from above, with a
/// quarter of the triangles of the chunks. They have the ground, the leaves on
/// plain trunks and the boulders. Chunks with buildings aren't in them.
class FarLand {
 public:
  /// Chunks along the side of a sector.
  static constexpr int kChunks = 2;

  struct Sector {
    std::vector<Model> models;
    BoundingBox box{};
    /// Indices of the chunks that it stands for.
    std::vector<int> chunks;
  };

  /// Reads the sketches of the chunks, which can be freed after it.
  FarLand(const Terrain& terrain, const Soil& soil,
          const std::vector<Chunk>& chunks, Shader shader);
  ~FarLand();

  FarLand(const FarLand&) = delete;
  FarLand& operator=(const FarLand&) = delete;

  const std::vector<Sector>& sectors() const { return sectors_; }

 private:
  std::vector<Sector> sectors_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FAR_LAND_H_
