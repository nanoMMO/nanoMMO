#include "client/figures/head.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/solids.h"

namespace nanommo {

namespace {

// Exponents of the outline where it's round.
constexpr float kRound = 2.2f;

float Smooth(float from, float to, float x) {
  const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float Norm(float a, float b, float exponent) {
  return std::pow(std::pow(a, exponent) + std::pow(b, exponent),
                  1.0f / exponent);
}

}  // namespace

HeadBall HeadBallOf(const Model& model, const std::vector<figures::Part>& body,
                    float metre) {
  HeadBall ball;
  const int head = BoneNamed(model, "Head");
  if (head < 0) {
    return ball;
  }
  for (const figures::Part& part : body) {
    if (part.shape() == figures::Part::SHAPE_BALL && part.bone() == "Head" &&
        part.from().empty() && part.size().x() * metre > ball.radius) {
      ball.radius = part.size().x() * metre;
      const figures::Offset& off = part.from_offset();
      ball.middle =
          Vector3Add(model.skeleton.bindPose[head].translation,
                     {off.x() * metre, off.y() * metre, off.z() * metre});
    }
  }
  return ball;
}

HeadShape::HeadShape(const figures::Head& head, const HeadBall& ball)
    : head_(head), ball_(head.width() > 0.0f ? ball : HeadBall{}) {}

float HeadShape::Reach(Vector3 way) const {
  float reach = 1.0f;
  // The norm grows nearly in proportion to `reach`, so this converges fast.
  for (int i = 0; i < 6; ++i) {
    const Vector3 p = Vector3Scale(way, reach);
    const float down = Smooth(0.0f, 1.0f, -p.y / head_.chin());
    const float wide = Lerp(head_.width(), head_.jaw(), down);
    const float around = Norm(
        std::fabs(p.x) / wide,
        std::fabs(p.z) / (p.z > 0.0f ? head_.face()
                                     : Lerp(head_.back(), head_.nape(), down)),
        p.z > 0.0f ? head_.flat_face() : kRound);
    // The nape stays round.
    const float under =
        head_.flat_chin() > 0.0f
            ? Lerp(kRound, head_.flat_chin(), Smooth(-0.3f, 0.5f, p.z))
            : kRound;
    const float norm =
        Norm(around, std::fabs(p.y) / (p.y > 0.0f ? head_.top() : head_.chin()),
             p.y > 0.0f ? head_.flat_top() : under);
    reach /= std::max(norm, 0.1f);
  }
  return reach;
}

Vector3 HeadShape::At(Vector3 p) const {
  if (ball_.radius <= 0.0f) {
    return p;
  }
  const Vector3 from = Vector3Subtract(p, ball_.middle);
  const float away = Vector3Length(from) / ball_.radius;
  if (away < 1e-3f || away >= kEnd) {
    return p;
  }
  const Vector3 way = Vector3Normalize(from);
  const float share = std::min(away, 1.0f) * (1.0f - Smooth(1.0f, kEnd, away));
  return Vector3Add(
      p, Vector3Scale(way, (Reach(way) - 1.0f) * share * ball_.radius));
}

Vector3 HeadShape::NormalAt(Vector3 p, Vector3 normal) const {
  if (ball_.radius <= 0.0f ||
      Vector3Distance(p, ball_.middle) >= kEnd * ball_.radius) {
    return normal;
  }
  // The images of two tangents span the new surface.
  const float step = 0.01f * ball_.radius;
  const std::pair<Vector3, Vector3> across = Across(normal);
  const auto along = [&](Vector3 way) {
    const Vector3 off = Vector3Scale(way, step);
    return Vector3Subtract(At(Vector3Add(p, off)), At(Vector3Subtract(p, off)));
  };
  return Vector3Normalize(
      Vector3CrossProduct(along(across.first), along(across.second)));
}

}  // namespace nanommo
