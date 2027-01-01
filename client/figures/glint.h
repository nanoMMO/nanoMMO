#ifndef NANOMMO_CLIENT_FIGURES_GLINT_H_
#define NANOMMO_CLIENT_FIGURES_GLINT_H_

#include <raylib.h>

#include "client/figures/held_pass.h"

namespace nanommo {

/// A star with four points that runs over what shines, turned to the camera.
class Glint {
 public:
  Glint();
  ~Glint();

  Glint(const Glint&) = delete;
  Glint& operator=(const Glint&) = delete;

  /// It grows and goes out over a `share` from 0 to 1, up to `size` meters from
  /// its middle to its points.
  void Draw(HeldPass& pass, Vector3 at, const Camera3D& camera, float share,
            float size) const;

 private:
  Mesh star_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_GLINT_H_
