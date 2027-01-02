#include "client/render/parting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

// Opacity that leaves and street furniture lose at most in front of the player.
// The plain boards and cloth of a stall hide more than leaves do.
constexpr float kLeavesThin = 0.55f;
constexpr float kFurnitureThins = 0.7f;

// Meters from the lens. A sign is 1 m tall, which is 30% of the height of the
// picture at the first and 70% at the second.
constexpr float kSignsWhole = 3.6f;
constexpr float kSignsGone = 1.5f;

// Inner and outer radius of the soft edge, as fractions of the thinned part.
constexpr float kInside = 0.7f;
constexpr float kOutside = 1.6f;

// Meters in front of the player where the effect fades out.
constexpr float kBeside = 0.25f;
constexpr float kBefore = 0.9f;

// Meters above the player's chest. Branches blend from wood to leaves.
constexpr float kBoughs = 4.0f;
constexpr float kAmongLeaves = 9.0f;

// Meters at the player from the middle of the body. A trunk that hides the body
// up to kCovers on both sides fades, until its edge is kClears away. At rest it
// fades from the middle on, where it hides half of the body.
constexpr float kCovers = 0.2f;
constexpr float kCoversAtRest = 0.0f;
constexpr float kClears = 0.3f;

// Meters a second, below which the camera and the player count as at rest.
constexpr float kRests = 1.5f;

// Meters from the chest to the feet and to the top of the head.
constexpr float kFeet = 1.3f;
constexpr float kHead = 0.7f;

// Meters from the line of sight to the edge of the trunk, as projected to the
// player. Negative on the line. Infinity for a trunk behind the camera, beside
// or behind the player, or under the line.
float OffSight(const Camera3D& camera, const Trunk& trunk) {
  constexpr float kOpen = std::numeric_limits<float>::infinity();
  const Vector2 way{camera.target.x - camera.position.x,
                    camera.target.z - camera.position.z};
  const Vector2 apart{trunk.foot.x - camera.position.x,
                      trunk.foot.z - camera.position.z};
  const float far = Vector2Length(way);
  const float along = Vector2DotProduct(way, apart) / std::max(far, 0.01f);
  if (along <= 0.0f || along >= far - 0.2f) {
    return kOpen;
  }
  const float share = along / far;
  const float sight =
      std::lerp(camera.position.y, camera.target.y, share) - trunk.foot.y;
  if (sight - kFeet * share > trunk.height || sight + kHead * share < 0.0f) {
    return kOpen;
  }
  return (std::abs(way.x * apart.y - way.y * apart.x) / far - trunk.radius) /
         share;
}

float Ramp(float at, float from, float to) {
  const float t = std::clamp((at - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

}  // namespace

Parting::Give Parting::Mixed(const Give& a, const Give& b, float share) {
  return {.gone = std::lerp(a.gone, b.gone, share),
          .whole = std::lerp(a.whole, b.whole, share),
          .wide = std::lerp(a.wide, b.wide, share),
          .tall = std::lerp(a.tall, b.tall, share),
          .thins = std::lerp(a.thins, b.thins, share)};
}

Parting::Parting(const Camera3D& camera) : lens_(camera.position) {
  const Vector3 toward = Vector3Subtract(camera.target, camera.position);
  far_ = std::max(Vector3Length(toward), 0.01f);
  way_ = Vector3Scale(toward, 1.0f / far_);
  up_ = Vector3CrossProduct(
      Vector3Normalize(Vector3CrossProduct(way_, camera.up)), way_);
  // Larger at a distance, where a crown covers more of a smaller player.
  const float leaves = std::clamp(1.0f + 0.2f * far_, 2.0f, 6.0f);
  leaves_ = {.gone = 0.35f * leaves,
             .whole = leaves,
             .wide = 1.0f + 0.13f * far_,
             .tall = 1.4f + 0.13f * far_,
             .thins = kLeavesThin};
  // Trunks and walls stay solid between the camera and the player.
  wood_ = {.gone = 0.3f, .whole = 1.0f, .thins = kLeavesThin};
  built_ = {.gone = 0.25f, .whole = 0.6f};
  furniture_ = {.gone = wood_.gone,
                .whole = wood_.whole,
                .wide = leaves_.wide,
                .tall = leaves_.tall,
                .thins = kFurnitureThins};
  signs_ = {.gone = kSignsGone,
            .whole = kSignsWhole,
            .wide = leaves_.wide,
            .tall = leaves_.tall,
            .thins = 1.0f};
  const float ends = kOutside * std::max(leaves_.wide, leaves_.tall);
  const float around = std::max(leaves_.whole, signs_.whole);
  zone_ = {Vector3Min(Vector3SubtractValue(lens_, around),
                      Vector3SubtractValue(camera.target, ends)),
           Vector3Max(Vector3AddValue(lens_, around),
                      Vector3AddValue(camera.target, ends))};
}

const Parting::Give& Parting::GiveOf(Of what) const {
  switch (what) {
    case Of::kBuilt:
      return built_;
    case Of::kFurniture:
      return furniture_;
    case Of::kSigns:
      return signs_;
    case Of::kLeaves:
    case Of::kWood:
      break;
  }
  return leaves_;
}

float Parting::Left(Vector3 at, Of what) const {
  const Vector3 apart = Vector3Subtract(at, lens_);
  const float over = apart.y - far_ * way_.y;
  const Give give = what == Of::kWood ? Mixed(wood_, leaves_,
                                              Ramp(over, kBoughs, kAmongLeaves))
                                      : GiveOf(what);
  const float near = Ramp(Vector3Length(apart), give.gone, give.whole);
  const float along = Vector3DotProduct(apart, way_);
  if (along <= 0.0f || give.wide <= 0.0f) {
    return near;
  }
  const Vector3 seen = Vector3Scale(
      Vector3Subtract(Vector3Scale(apart, 1.0f / std::max(along, 0.01f)), way_),
      far_);
  const float up = Vector3DotProduct(seen, up_);
  const float aside =
      std::sqrt(std::max(Vector3DotProduct(seen, seen) - up * up, 0.0f));
  const float off = std::hypot(aside / give.wide, up / give.tall);
  const float covers = give.thins * (1.0f - Ramp(off, kInside, kOutside)) *
                       Ramp(far_ - along, kBeside, kBefore);
  return std::min(near, 1.0f - covers);
}

bool Parting::Reaches(const BoundingBox& box, Of what) const {
  if (!CheckCollisionBoxes(box, zone_)) {
    return false;
  }
  const Give& give = GiveOf(what);
  const auto away = [&](Vector3 at) {
    return Vector3Distance(at, Vector3Clamp(at, box.min, box.max));
  };
  if (away(lens_) < give.whole) {
    return true;
  }
  // Approximates the cone by spheres.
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

void Parting::Shade(const Uniforms& shader, Of what) const {
  const auto give = [&](const char* name, const Give& give) {
    shader.Set(name, Vector4{give.gone, give.whole, give.wide, give.tall});
  };
  shader.Set("lens", lens_);
  shader.Set("toPlayer", Vector4{way_.x, way_.y, way_.z, far_});
  shader.Set("upward", up_);
  shader.Set("thins", GiveOf(what).thins);
  const Give& gives = GiveOf(what);
  give("leavesGive", gives);
  give("woodGives", &gives == &leaves_ ? wood_ : gives);
}

bool TrunkFades::AtRest(const Camera3D& camera, float seconds) const {
  const float most = kRests * seconds;
  return last_ && Vector3Distance(last_->target, camera.target) < most &&
         Vector3Distance(last_->position, camera.position) < most;
}

void TrunkFades::Update(const Camera3D& camera, std::span<const Trunk> trunks,
                        float seconds) {
  const bool rests = AtRest(camera, seconds);
  const float waits = rests ? kWaitsAtRest : kWaits;
  const float covers = rests ? kCoversAtRest : kCovers;
  last_ = camera;
  // Those that fade already come first, then the most central ones.
  std::vector<std::tuple<bool, float, int>> covering;
  for (std::size_t k = 0; k < trunks.size(); ++k) {
    const int trunk = static_cast<int>(k);
    const auto before = covering_.find(trunk);
    const bool solid =
        before == covering_.end() || before->second.faded <= 0.0f;
    const float off = OffSight(camera, trunks[k]);
    if (off < (solid ? -covers : kClears)) {
      covering.emplace_back(solid, off, trunk);
    }
  }
  std::ranges::sort(covering);
  if (covering.size() > kMost) {
    covering.resize(kMost);
  }
  std::map<int, Covering> now;
  for (const auto& [solid, off, trunk] : covering) {
    Covering& one = now[trunk];
    const auto before = covering_.find(trunk);
    one = before != covering_.end() ? before->second : Covering{};
    one.seconds += seconds;
    if (one.faded > 0.0f || one.seconds > waits) {
      one.faded = std::min(one.faded + seconds / kFades, 1.0f);
    }
  }
  for (const auto& [trunk, before] : covering_) {
    const float faded = before.faded - seconds / kFades;
    if (faded > 0.0f && !now.contains(trunk)) {
      now[trunk] = {.faded = faded};
    }
  }
  covering_ = std::move(now);
}

float TrunkFades::Left(int trunk) const {
  const auto found = covering_.find(trunk);
  return found == covering_.end()
             ? 1.0f
             : std::lerp(1.0f, kLeft, Ramp(found->second.faded, 0.0f, 1.0f));
}

std::vector<int> TrunkFades::fading() const {
  std::vector<int> fading;
  for (const auto& [trunk, covering] : covering_) {
    if (covering.faded > 0.0f) {
      fading.push_back(trunk);
    }
  }
  return fading;
}

}  // namespace nanommo
