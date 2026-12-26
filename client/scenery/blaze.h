#ifndef NANOMMO_CLIENT_SCENERY_BLAZE_H_
#define NANOMMO_CLIENT_SCENERY_BLAZE_H_

#include <functional>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/live_mesh.h"
#include "client/scenery/territory.h"

namespace nanommo {

/// Flames on figures that lava has set on fire, drawn as solid tongues that
/// face the camera.
///
/// ```
///        )
///      ( |)        three layers, 3 cm apart: dark ink, orange and pale
///     ( ||  )
///      \()_/   --  on the body, or on the surface over it
/// ```
class Blaze {
 public:
  explicit Blaze(Shader shader);

  /// `surface` is the height of the waves at a place, in meters. Figures
  /// outside of the territory have their flames in another land.
  void Update(const std::vector<Figure>& figures, const Camera3D& camera,
              const std::function<float(float x, float z)>& surface,
              float seconds, const Territory& territory = {});

  void Draw() const { mesh_.Draw(); }

  int triangles() const { return mesh_.triangles(); }

 private:
  LiveMesh mesh_;
  float clock_ = 0.0f;
  float held_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BLAZE_H_
