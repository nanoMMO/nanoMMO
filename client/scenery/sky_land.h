#ifndef NANOMMO_CLIENT_SCENERY_SKY_LAND_H_
#define NANOMMO_CLIENT_SCENERY_SKY_LAND_H_

#include <memory>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/breeze.h"
#include "client/scenery/foliage.h"
#include "client/scenery/grass.h"
#include "client/scenery/ground.h"
#include "client/scenery/tread.h"
#include "client/scenery/undergrowth.h"
#include "common/content/world.pb.h"
#include "common/terrain/sky_islands.h"

namespace nanommo {

/// Vertical offset of a floating island. Meters. Client-side, the server uses
/// SkyIsland::height.
float BobOf(const SkyIsland& island, float seconds);

/// Top surface, clipped along the edge. Appends the points of the edge to
/// `rim`, in order around the center.
void AddSkyTop(Triangles& triangles, const SkyIslands& sky, int island,
               const Soil& soil, std::vector<Vector3>& rim);

/// Overhanging turf, earth and rock below the edge, with roots and crags.
std::vector<Face> SkyUnderside(const SkyIslands& sky, int island,
                               const std::vector<Vector3>& rim,
                               const Look& look, const Stones& stones);

/// The floating islands of a land, except their waterfalls.
class SkyLand {
 public:
  struct Island {
    Model model{};
    BoundingBox box{};
    int triangles = 0;
    /// How many triangles at the front are bark, for bark.vert.
    int bark = 0;
  };

  SkyLand(ProgramPool& programs, const SkyIslands& sky, const Look& look,
          const world::Land& own, const world::Biome& biome, Shader shader);
  ~SkyLand();

  SkyLand(const SkyLand&) = delete;
  SkyLand& operator=(const SkyLand&) = delete;

  /// `feet` press the grass around `middle`.
  void Update(float seconds, const Breeze& breeze, Vector2 middle,
              std::span<const Foot> feet);

  /// Vertical offset of the nearest island. See BobOf().
  float LiftAt(float x, float z) const;
  /// The offset for a body, which fades with the distance to the island at
  /// rest. That keeps a flyer's path smooth on the way in and out.
  float Carry(Vector3 at) const;
  float Lift(int island) const { return BobOf(sky_.islands()[island], clock_); }
  std::vector<float> Lifts() const;

  const SkyIslands& sky() const { return sky_; }
  const std::vector<Island>& islands() const { return islands_; }

  /// nullptr if the biome has none.
  Grass* grass() const { return grass_.get(); }
  Undergrowth* undergrowth() const { return undergrowth_.get(); }
  Foliage& foliage() const { return *foliage_; }

 private:
  const SkyIslands& sky_;
  std::vector<Island> islands_;
  std::unique_ptr<Grass> grass_;
  std::unique_ptr<Undergrowth> undergrowth_;
  std::unique_ptr<Foliage> foliage_;
  float clock_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SKY_LAND_H_
