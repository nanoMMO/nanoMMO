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

// Half the width of the ridge down the face.
constexpr float kRidge = 0.75f;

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
      ball.joint = model.skeleton.bindPose[head].translation;
      ball.middle = Vector3Add(
          ball.joint, {off.x() * metre, off.y() * metre, off.z() * metre});
    }
  }
  return ball;
}

HeadShape::HeadShape(const figures::Head& head, const HeadBall& ball)
    : head_(head), ball_(head.width() > 0.0f ? ball : HeadBall{}) {}

float HeadShape::Reach(Vector3 way) const {
  // The norm grows in proportion to `reach`, which makes one step exact. Below
  // the middle the jaw and the chin change with the height, and it converges.
  const int steps = way.y < 0.0f ? 6 : 1;
  constexpr float kClose = 1e-6f;
  float reach = 1.0f;
  float norm = 0.0f;
  for (int i = 0; i < steps && std::fabs(norm - 1.0f) > kClose; ++i) {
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
    norm =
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
  if (away >= kEnd) {
    return p;
  }
  const float pull = 1.0f - Smooth(1.0f, kEnd, away);
  if (away < 1e-3f) {
    return Sized(p, pull);
  }
  const Vector3 way = Vector3Normalize(from);
  const float share = std::min(away, 1.0f) * pull;
  // Lower on the forehead, which the hair lies on.
  const float ridge =
      head_.ridge() * std::max(1.0f - std::fabs(way.x) / kRidge, 0.0f) *
      Smooth(0.0f, 0.6f, way.z) * (1.0f - 0.7f * Smooth(0.1f, 0.7f, way.y));
  const Vector3 by =
      Vector3Add(Vector3Scale(way, Reach(way) - 1.0f), {0.0f, 0.0f, ridge});
  return Sized(Vector3Add(p, Vector3Scale(by, share * ball_.radius)), pull);
}

Vector3 HeadShape::Sized(Vector3 p, float pull) const {
  const float size = head_.size() > 0.0f ? head_.size() : 1.0f;
  const Vector3 by =
      Vector3Add(Vector3Scale(Vector3Subtract(p, ball_.joint), size - 1.0f),
                 {0.0f, head_.raise() * ball_.radius, 0.0f});
  return Vector3Add(p, Vector3Scale(by, pull));
}

bool HeadShape::Creases(Vector3 p) const {
  return ball_.radius > 0.0f && head_.ridge() > 0.0f &&
         std::fabs(p.x - ball_.middle.x) < 1e-3f * ball_.radius &&
         Vector3Distance(p, ball_.middle) < kEnd * ball_.radius;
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
