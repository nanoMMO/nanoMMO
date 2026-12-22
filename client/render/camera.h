#ifndef NANOMMO_CLIENT_RENDER_CAMERA_H_
#define NANOMMO_CLIENT_RENDER_CAMERA_H_

#include <span>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

Camera3D GameCamera();

/// A box that a camera stays out of, such as a house, turned as `right` says.
struct Bulk {
  Vector3 at{};
  Vector3 right{1.0f, 0.0f, 0.0f};
  float half_x = 0.0f;
  float half_z = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
};

/// In meters, how far a ray goes before it meets one of them, or `far`.
float ClearFor(Vector3 from, Vector3 way, float far,
               std::span<const Bulk> bulks);

/// Whether what fills the box would stand before a player at `target`.
bool Hides(const BoundingBox& box, Vector3 eye, Vector3 target);

/// Follows your player around, from behind and above.
class FollowCamera {
 public:
  static constexpr float kNearest = 4.0f;
  static constexpr float kFarthest = 40.0f;
  /// As near as a wall behind the player brings it.
  static constexpr float kCornered = 2.4f;

  /// In radians, with zoom as a share of the distance it's gliding to. It comes
  /// in front of what stands between it and the player, or over it in a corner.
  void Update(Vector3 player, float turn, float tilt, float zoom,
              const Terrain& terrain, std::span<const Bulk> bulks,
              float seconds);

  /// From the screen's direction to the world's.
  Vector3 Relative(Vector3 direction) const;

  const Camera3D& camera() const { return camera_; }

 private:
  float yaw_ = 0.0f;
  /// In radians.
  float pitch_ = 30.0f * DEG2RAD;
  /// In meters from the player's chest.
  float distance_ = 15.0f;
  float wanted_ = 15.0f;
  /// How far of that is clear, and how much higher than its pitch it looks.
  float open_ = kFarthest;
  float raised_ = 0.0f;
  Camera3D camera_ = GameCamera();
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CAMERA_H_
