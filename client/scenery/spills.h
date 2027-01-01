#ifndef NANOMMO_CLIENT_SCENERY_SPILLS_H_
#define NANOMMO_CLIENT_SCENERY_SPILLS_H_

#include <raylib.h>

#include "client/render/uniforms.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/pools.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Falling water and pools of a town's fountains, in one mesh.
class Spills {
 public:
  Spills(const FountainWater& water, const Liquid& liquid);
  ~Spills();

  Spills(const Spills&) = delete;
  Spills& operator=(const Spills&) = delete;

  /// For after the sea. Writes depth, and lowers the alpha of the frame, which
  /// masks the outlines, by how much the water hides.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere,
            float seconds) const;

  int triangles() const { return model_.meshes[0].triangleCount; }

  Shader shader() const { return shader_; }

 private:
  Shader shader_;
  Uniforms uniforms_{shader_};
  Model model_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SPILLS_H_
