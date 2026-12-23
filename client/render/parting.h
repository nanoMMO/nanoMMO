#ifndef NANOMMO_CLIENT_RENDER_PARTING_H_
#define NANOMMO_CLIENT_RENDER_PARTING_H_

#include <raylib.h>

namespace nanommo {

/// Dissolves trees and buildings close to the lens, and thins leaves in a cone
/// from the camera to the player. Same math as parting.glsl.
class Parting {
 public:
  enum class Of { kLeaves, kWood, kBuilt };

  explicit Parting(const Camera3D& camera);

  /// Opacity at a point, [0, 1].
  float Left(Vector3 at, Of what) const;

  /// Conservative test. False if the whole box stays opaque.
  bool Reaches(const BoundingBox& box, bool built) const;

  /// `built` selects the parameters for buildings instead of trees.
  void Shade(Shader shader, bool built) const;

 private:
  /// Meters. Distances from the camera where it's gone and where it's opaque,
  /// and the half size of the thinned part at the player, 0 for none.
  struct Give {
    float gone = 0.0f;
    float whole = 0.0f;
    float wide = 0.0f;
    float tall = 0.0f;
  };

  static Give Mixed(const Give& a, const Give& b, float share);

  /// Bounds of the affected volume.
  BoundingBox zone_{};
  Vector3 lens_{};
  Vector3 way_{};
  Vector3 up_{};
  float far_ = 0.0f;
  Give leaves_;
  Give wood_;
  Give built_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PARTING_H_
