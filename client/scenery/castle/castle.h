#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_CASTLE_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_CASTLE_H_

#include <functional>
#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/castle/model.h"
#include "client/scenery/castle/parts.h"
#include "common/content/castle.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A part of a castle in one draw or two, a tower or a floor of a wing.
struct CastlePart {
  Mesh main{};
  /// Drawn from nearby, on top of main.
  Mesh fine{};
  /// Drawn in its place from too far off to see in, over the doorways.
  Mesh shut{};
  BoundingBox box{};
  /// Drawn from this near alone, or 0 for a part seen from afar.
  float near = 0.0f;
  bool inside = false;
};

/// A castle's meshes and lights, made from the plan its walkers go by.
class Castle {
 public:
  Castle(const castle::Castle& castle, const Terrain& terrain,
         const Look& look);
  ~Castle();

  Castle(const Castle&) = delete;
  Castle& operator=(const Castle&) = delete;

  /// The world's own with masonry.glsl, for the light and the fog.
  Shader shader() const { return shader_; }

  /// The parts that `shown` takes, with their details within `fine` meters.
  void Draw(
      Vector3 eye, float fine,
      const std::function<bool(const BoundingBox&)>& shown,
      const std::function<void(const Mesh&, const Material&)>& draw) const;

  /// What burns inside, whose light the walls have in their meshes, and what
  /// burns in the open.
  const std::vector<Lamp>& lamps() const { return lamps_; }
  const std::vector<Lamp>& lanterns() const { return lanterns_; }
  const std::vector<Spout>& spouts() const { return spouts_; }

  /// Whether there's a roof over the place, with walls round it.
  bool Indoors(Vector3 at) const;

  /// How brightly its torches light the place from all round, from 0 to 1.
  float Torchlit(Vector3 at) const;

  /// Adds the torches near the place, and at night the lanterns.
  void Lights(Vector3 at, float lamplight, float clock,
              std::vector<PointLight>& lights) const;

  const std::vector<CastlePart>& parts() const { return parts_; }

 private:
  void Keep(const CastleModel::Part& made);

  Shader shader_{};
  Texture2D noise_{};
  Material material_{};
  std::vector<CastlePart> parts_;
  std::vector<Lamp> lamps_;
  std::vector<Lamp> lanterns_;
  std::vector<Spout> spouts_;
  std::vector<BoundingBox> rooms_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_CASTLE_H_
