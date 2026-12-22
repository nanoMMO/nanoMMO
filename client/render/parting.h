#ifndef NANOMMO_CLIENT_RENDER_PARTING_H_
#define NANOMMO_CLIENT_RENDER_PARTING_H_

#include <raylib.h>

namespace nanommo {

/// How trees and buildings give way to a camera that follows the player at its
/// target, near the lens and where they'd cover the player. parting.glsl draws
/// it.
class Parting {
 public:
  enum class Of { kLeaves, kWood, kBuilt };

  explicit Parting(const Camera3D& camera);

  /// From 0, gone, to 1, as whole as from afar.
  float Left(Vector3 at, Of what) const;

  /// False where a tree or a building that fills the box is whole.
  bool Reaches(const BoundingBox& box, bool built) const;

  /// For trees, or for buildings.
  void Shade(Shader shader, bool built) const;

 private:
  /// In meters. The hole is half its width and height, at the player.
  struct Give {
    float gone = 0.0f;
    float whole = 0.0f;
    float wide = 0.0f;
    float tall = 0.0f;
  };

  static Give Mixed(const Give& a, const Give& b, float share);

  /// Round all that Reaches can say yes to.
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
