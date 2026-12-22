#include "client/render/parting.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <raymath.h>

namespace nanommo {

namespace {

// As shares of the hole's size, where its soft edge starts and ends.
constexpr float kInside = 0.7f;
constexpr float kOutside = 1.6f;

// In meters before the player, for a tree beside them to stay.
constexpr float kBeside = 0.25f;
constexpr float kBefore = 0.9f;

// In meters over the player's chest, from where the boughs go with the leaves.
constexpr float kBoughs = 4.0f;
constexpr float kAmongLeaves = 9.0f;

float Ramp(float at, float from, float to) {
  const float t = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

}  // namespace

Parting::Give Parting::Mixed(const Give& a, const Give& b, float share) {
  return {.gone = std::lerp(a.gone, b.gone, share),
          .whole = std::lerp(a.whole, b.whole, share),
          .wide = std::lerp(a.wide, b.wide, share),
          .tall = std::lerp(a.tall, b.tall, share)};
}

Parting::Parting(const Camera3D& camera) : lens_(camera.position) {
  const Vector3 toward = Vector3Subtract(camera.target, camera.position);
  far_ = std::max(Vector3Length(toward), 0.01f);
  way_ = Vector3Scale(toward, 1.0f / far_);
  up_ = Vector3CrossProduct(
      Vector3Normalize(Vector3CrossProduct(way_, camera.up)), way_);
  // From further away, more of a crown is in the way and the player is smaller.
  const float leaves = std::clamp(1.5f + 0.3f * far_, 3.0f, 10.0f);
  const float wood = std::clamp(1.2f + 0.12f * far_, 2.0f, 5.0f);
  leaves_ = {.gone = 0.35f * leaves,
             .whole = leaves,
             .wide = 1.0f + 0.13f * far_,
             .tall = 1.4f + 0.13f * far_};
  wood_ = {.gone = 0.3f * wood,
           .whole = wood,
           .wide = 0.75f + 0.025f * far_,
           .tall = 1.4f + 0.06f * far_};
  // The camera keeps out of houses, and in a lane their walls are close by.
  built_ = {
      .gone = 0.35f, .whole = 1.2f, .wide = wood_.wide, .tall = wood_.tall};
  const float ends =
      kOutside * std::max({leaves_.wide, leaves_.tall, wood_.tall});
  zone_ = {Vector3Min(Vector3SubtractValue(lens_, leaves_.whole),
                      Vector3SubtractValue(camera.target, ends)),
           Vector3Max(Vector3AddValue(lens_, leaves_.whole),
                      Vector3AddValue(camera.target, ends))};
}

float Parting::Left(Vector3 at, Of what) const {
  const Vector3 apart = Vector3Subtract(at, lens_);
  const float over = apart.y - far_ * way_.y;
  const Give give =
      what == Of::kBuilt ? built_
      : what == Of::kLeaves
          ? leaves_
          : Mixed(wood_, leaves_, Ramp(over, kBoughs, kAmongLeaves));
  const float near = Ramp(Vector3Length(apart), give.gone, give.whole);
  const float along = Vector3DotProduct(apart, way_);
  if (along <= 0.0f) {
    return near;
  }
  const Vector3 seen = Vector3Scale(
      Vector3Subtract(Vector3Scale(apart, 1.0f / std::max(along, 0.01f)), way_),
      far_);
  const float up = Vector3DotProduct(seen, up_);
  const float aside =
      std::sqrt(std::max(Vector3DotProduct(seen, seen) - up * up, 0.0f));
  const float off = std::hypot(aside / give.wide, up / give.tall);
  const float covers = (1.0f - Ramp(off, kInside, kOutside)) *
                       Ramp(far_ - along, kBeside, kBefore);
  return std::min(near, 1.0f - covers);
}

bool Parting::Reaches(const BoundingBox& box, bool built) const {
  if (!CheckCollisionBoxes(box, zone_)) {
    return false;
  }
  // Of a tree's two, the leaves give way the furthest.
  const Give& give = built ? built_ : leaves_;
  const auto away = [&](Vector3 at) {
    return Vector3Distance(at, Vector3Clamp(at, box.min, box.max));
  };
  if (away(lens_) < give.whole) {
    return true;
  }
  // Balls along the cone to the player, each as wide as the stretch it covers.
  constexpr int kBalls = 12;
  const float widest = kOutside * std::max(give.wide, give.tall);
  const float step = far_ / kBalls;
  for (int ball = 0; ball < kBalls; ++ball) {
    const float middle = (static_cast<float>(ball) + 0.5f) * step;
    const float reach =
        std::hypot(widest * (middle + 0.5f * step) / far_, 0.5f * step);
    if (away(Vector3Add(lens_, Vector3Scale(way_, middle))) < reach) {
      return true;
    }
  }
  return false;
}

void Parting::Shade(Shader shader, bool built) const {
  const auto set = [&](const char* name, const void* value, int type) {
    SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
  };
  const std::array<float, 4> to_player = {way_.x, way_.y, way_.z, far_};
  set("lens", &lens_, SHADER_UNIFORM_VEC3);
  set("toPlayer", to_player.data(), SHADER_UNIFORM_VEC4);
  set("upward", &up_, SHADER_UNIFORM_VEC3);
  set("leavesGive", built ? &built_ : &leaves_, SHADER_UNIFORM_VEC4);
  set("woodGives", built ? &built_ : &wood_, SHADER_UNIFORM_VEC4);
}

}  // namespace nanommo
