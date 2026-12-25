#include "client/render/rock_cut.h"

#include <algorithm>
#include <cmath>

#include <raymath.h>

namespace nanommo {

namespace {

float Smooth(float from, float to, float at) {
  const float t = Clamp((at - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

}  // namespace

RockCut::RockCut(const Terrain& terrain, Vector3 eye, Vector3 target)
    : terrain_(&terrain), eye_{eye.x, eye.z} {
  if (terrain.shape().canyons.empty()) {
    return;
  }
  const Vector2 to = Vector2Subtract({target.x, target.z}, eye_);
  far_ = Vector2Length(to);
  way_ = Vector2Normalize(to);
  inside_ = Smooth(-0.6f, 0.4f, terrain.FromCanyons(eye.x, eye.z));
}

float RockCut::Left(float x, float z) const {
  // Meters aside, past which a column is out of the picture.
  constexpr float kAside = 16.0f;
  constexpr float kStep = 0.6f;
  // Meters into the way, clear of the stubs along the walls.
  constexpr float kOpen = 0.8f;
  const Vector2 at = Vector2Subtract({x, z}, eye_);
  const float along = Vector2DotProduct(at, way_);
  const float beyond = Smooth(far_ - 0.4f, far_ + 1.0f, along);
  if (!cuts() || beyond >= 1.0f ||
      std::fabs(at.x * way_.y - at.y * way_.x) > kAside) {
    return 1.0f;
  }
  const int steps = static_cast<int>(Vector2Length(at) / kStep);
  for (int k = 1; k < steps; ++k) {
    const float share = static_cast<float>(k) / static_cast<float>(steps);
    if (terrain_->FromCanyons(eye_.x + share * at.x, eye_.y + share * at.y) <
        -kOpen) {
      return 1.0f;
    }
  }
  return std::max(beyond, 1.0f - inside_);
}

}  // namespace nanommo
