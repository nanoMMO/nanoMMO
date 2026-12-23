#ifndef NANOMMO_CLIENT_FIGURES_HEAD_H_
#define NANOMMO_CLIENT_FIGURES_HEAD_H_

#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "common/content/figures.pb.h"

namespace nanommo {

/// The "Head" bone's biggest ball in the bind pose, in model units. A radius of
/// 0 for none.
struct HeadBall {
  Vector3 middle{};
  float radius = 0.0f;
};

HeadBall HeadBallOf(const Model& model, const std::vector<figures::Part>& body,
                    float metre);

/// Deforms space so that the head's ball gets the outline of a head. Hair and
/// hats, which are made for the ball, go through it too. It moves nothing
/// farther than kEnd radii from the middle.
class HeadShape {
 public:
  static constexpr float kEnd = 1.9f;

  /// Moves nothing.
  HeadShape() = default;
  HeadShape(const figures::Head& head, const HeadBall& ball);

  /// Whether a ball around `middle` is the head's.
  bool Shapes(Vector3 middle) const {
    return ball_.radius > 0.0f &&
           Vector3Distance(middle, ball_.middle) < 0.01f * ball_.radius;
  }

  Vector3 At(Vector3 p) const;
  /// Of a surface that had `normal` at p.
  Vector3 NormalAt(Vector3 p, Vector3 normal) const;

 private:
  // Radius of the outline along a unit vector, in head radii.
  float Reach(Vector3 way) const;

  figures::Head head_;
  HeadBall ball_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_HEAD_H_
