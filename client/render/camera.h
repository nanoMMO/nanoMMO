#ifndef NANOMMO_CLIENT_RENDER_CAMERA_H_
#define NANOMMO_CLIENT_RENDER_CAMERA_H_

#include <algorithm>
#include <limits>
#include <span>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

Camera3D GameCamera();

/// Oriented box that blocks the camera, such as a house. `right` is the local x
/// axis. The sides lean in by lean_x and lean_z meters at the top, for a roof.
struct Bulk {
  Vector3 at{};
  Vector3 right{1.0f, 0.0f, 0.0f};
  float half_x = 0.0f;
  float half_z = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  float lean_x = 0.0f;
  float lean_z = 0.0f;
};

/// Meters along a ray to the first box, or `far`. `way` is a unit vector.
float ClearFor(Vector3 from, Vector3 way, float far,
               std::span<const Bulk> bulks);

/// Whether a box is between the eye and a player at `target`.
bool Hides(const BoundingBox& box, Vector3 eye, Vector3 target);

/// Third-person orbit camera. Raises the pitch behind houses, and moves closer
/// to the player if a wall is still in the way.
///
/// ```
///                      *  first pitch with kCornered clear,
///                    /    in steps of 4 degrees
///                  /
///                /  +--------+
///              /    |  Bulk  |
///     target o - - -|- - - - |- - *  set pitch
///            |      |        |
///     -------+------+--------+-------- ground
/// ```
class FollowCamera {
 public:
  static constexpr float kNearest = 4.0f;
  static constexpr float kFarthest = 40.0f;
  /// Minimum distance if a wall is close behind the player. Meters.
  static constexpr float kCornered = 2.4f;

  /// Angles in radians. zoom is a relative change of the target distance.
  /// Smoothing is exponential and independent of the frame rate.
  void Update(Vector3 player, float turn, float tilt, float zoom,
              const Terrain& terrain, std::span<const Bulk> bulks,
              float seconds);

  /// Puts the camera behind a player with this yaw. Radians.
  void Face(float yaw) { yaw_ = yaw + PI; }

  /// Rotates a direction from camera space to world space around the y axis.
  Vector3 Relative(Vector3 direction) const;

  /// Meters from the player's chest, after collision.
  float distance() const { return std::min({distance_, open_, room_}); }

  const Camera3D& camera() const { return camera_; }

 private:
  float yaw_ = 0.0f;
  /// Radians.
  float pitch_ = 30.0f * DEG2RAD;
  /// Meters, current and target distance set by zoom.
  float distance_ = 15.0f;
  float wanted_ = 15.0f;
  /// Clear distance past houses in meters, and the added pitch in radians.
  float open_ = kFarthest;
  float raised_ = 0.0f;
  /// Clear distance inside a castle, in meters.
  float room_ = std::numeric_limits<float>::max();
  Camera3D camera_ = GameCamera();
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CAMERA_H_
