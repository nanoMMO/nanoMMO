#include "client/render/camera.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

#include <raymath.h>

namespace nanommo {

namespace {

// Meters above the feet.
constexpr float kChest = 1.2f;

constexpr float kAboveGround = 1.0f;

// Pitch limits, which avoid a flip at the pole and views from below the ground.
constexpr float kLowest = 5.0f * DEG2RAD;
constexpr float kHighest = 80.0f * DEG2RAD;
// Limit of the pitch raised behind houses.
constexpr float kSteepest = 58.0f * DEG2RAD;

// Exponential rates per second.
constexpr float kGlide = 15.0f;
constexpr float kRise = 7.0f;
constexpr float kDuck = 14.0f;
constexpr float kRecover = 2.5f;

// Meters. Distance kept from a wall, clear distance that counts as free, and
// the rate per second to move back out.
constexpr float kShortOf = 0.45f;
constexpr float kRoomy = 3.0f;
// Meters. Minimum distance with a wall right behind the player.
constexpr float kPressed = 1.0f;
constexpr float kLetOut = 4.0f;

// Meters. Clearance to a castle's walls, and minimum distance to the chest.
constexpr float kRoom = 0.2f;
constexpr float kClosest = 0.35f;

}  // namespace

Camera3D GameCamera() {
  return {.position = {0.0f, 11.0f, 10.0f},
          .target = {0.0f, 0.0f, 0.0f},
          .up = {0.0f, 1.0f, 0.0f},
          .fovy = 50.0f,
          .projection = CAMERA_PERSPECTIVE};
}

float ClearFor(Vector3 from, Vector3 way, float far,
               std::span<const Bulk> bulks) {
  for (const Bulk& bulk : bulks) {
    const Vector3 to = Vector3Subtract(from, bulk.at);
    const Vector3& right = bulk.right;
    // Position in the box's frame, x along `right`, y above its base, z across.
    const Vector3 start = {to.x * right.x + to.z * right.z, from.y - bulk.low,
                           to.x * -right.z + to.z * right.x};
    const Vector3 step = {way.x * right.x + way.z * right.z, way.y,
                          way.x * -right.z + way.z * right.x};
    const float tall = bulk.high - bulk.low;
    float enters = 0.0f;
    float leaves = far;
    const auto within = [&](Vector3 out, float reach) {
      const float room = reach - Vector3DotProduct(out, start);
      const float closing = Vector3DotProduct(out, step);
      if (std::abs(closing) < 1e-6f) {
        leaves = room < 0.0f ? -1.0f : leaves;
      } else if (closing > 0.0f) {
        leaves = std::min(leaves, room / closing);
      } else {
        enters = std::max(enters, room / closing);
      }
    };
    within({0.0f, 1.0f, 0.0f}, tall);
    within({0.0f, -1.0f, 0.0f}, 0.0f);
    for (const float side : {-1.0f, 1.0f}) {
      within({side, bulk.lean_x / tall, 0.0f}, bulk.half_x);
      within({0.0f, bulk.lean_z / tall, side}, bulk.half_z);
    }
    if (enters < leaves) {
      far = std::min(far, enters);
    }
  }
  return far;
}

bool Hides(const BoundingBox& box, Vector3 eye, Vector3 target) {
  constexpr float kRoom = 0.35f;
  const Vector3 middle = Vector3Lerp(box.min, box.max, 0.5f);
  const Bulk bulk = {.at = middle,
                     .half_x = 0.5f * (box.max.x - box.min.x) + kRoom,
                     .half_z = 0.5f * (box.max.z - box.min.z) + kRoom,
                     .low = box.min.y - kRoom,
                     .high = box.max.y + kRoom};
  const float far = Vector3Distance(eye, target);
  const Vector3 way = Vector3Normalize(Vector3Subtract(target, eye));
  return ClearFor(eye, way, far, {&bulk, 1}) < far;
}

void FollowCamera::Update(Vector3 player, float turn, float tilt, float zoom,
                          const Terrain& terrain, std::span<const Bulk> bulks,
                          float seconds) {
  yaw_ += turn;
  pitch_ = std::clamp(pitch_ + tilt, kLowest, kHighest);
  wanted_ = std::clamp(wanted_ * (1.0f - zoom), kNearest, kFarthest);
  distance_ += (wanted_ - distance_) * (1.0f - std::exp(-kGlide * seconds));

  const Vector3 target{player.x, player.y + kChest, player.z};
  const auto back = [this](float pitch) {
    return Vector3{std::cos(pitch) * std::sin(yaw_), std::sin(pitch),
                   std::cos(pitch) * std::cos(yaw_)};
  };
  const auto clear = [&](float pitch) {
    return ClearFor(target, back(pitch), kFarthest + kShortOf, bulks) -
           kShortOf;
  };
  float pitch = pitch_;
  float roomiest = clear(pitch);
  const float steepest = std::max(pitch_, kSteepest);
  for (float at = pitch_; at < kHighest && roomiest < kRoomy;) {
    at = std::min(at + 4.0f * DEG2RAD, kHighest);
    pitch = clear(pitch) < kCornered ? std::min(at, steepest) : pitch;
    roomiest = std::max(roomiest, clear(at));
  }
  // Enclosed, as in an archway. Keep the pitch, Parting removes the obstacle.
  const bool under = roomiest < kRoomy;
  if (under) {
    pitch = pitch_;
  }
  raised_ += (pitch - pitch_ - raised_) * (1.0f - std::exp(-kRise * seconds));
  const Vector3 way = back(std::min(pitch_ + raised_, kHighest));
  const float open =
      under ? kFarthest
            : std::max(clear(std::min(pitch_ + raised_, kHighest)), kPressed);
  // In fast and out slowly, which avoids oscillation along a row of houses.
  open_ += (open - open_) *
           (1.0f - std::exp(-(open < open_ ? kDuck : kRecover) * seconds));
  const auto behind = [&](float distance) {
    return Vector3Add(target, Vector3Scale(way, distance));
  };
  if (terrain.storeys() == nullptr) {
    room_ = std::numeric_limits<float>::max();
  } else {
    // In immediately, which avoids clipping through the wall, and out smoothly.
    const Vector3 far = behind(kFarthest);
    const float roofed =
        kFarthest * terrain.storeys()->Clear({target.x, target.y, target.z},
                                             {far.x, far.y, far.z}, kRoom);
    room_ = std::max(
        std::min(roofed, room_ + (roofed - room_) *
                                     (1.0f - std::exp(-kLetOut * seconds))),
        kClosest);
    room_ = std::min(room_, kFarthest);
  }
  Vector3 position = behind(distance());
  // Keep the camera above the terrain behind the player.
  position.y = std::max(
      position.y, terrain.HeightUnder(position.x, position.y, position.z) +
                      std::min(kAboveGround, 0.3f * distance()));
  if (terrain.storeys() != nullptr) {
    // The raised position can be inside a ceiling.
    position = Vector3Lerp(
        target, position,
        terrain.storeys()->Clear({target.x, target.y, target.z},
                                 {position.x, position.y, position.z}, 0.0f));
  }
  camera_.position = position;
  camera_.target = target;
}

Vector3 FollowCamera::Relative(Vector3 direction) const {
  const float cos = std::cos(yaw_);
  const float sin = std::sin(yaw_);
  return {direction.x * cos + direction.z * sin, 0.0f,
          direction.z * cos - direction.x * sin};
}

}  // namespace nanommo
