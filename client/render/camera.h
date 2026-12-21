#ifndef NANOMMO_CLIENT_RENDER_CAMERA_H_
#define NANOMMO_CLIENT_RENDER_CAMERA_H_

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

Camera3D GameCamera();

/// Follows your player around, from behind and above.
class FollowCamera {
 public:
  static constexpr float kNearest = 4.0f;
  static constexpr float kFarthest = 40.0f;

  /// In radians, with zoom as a share of the distance it's gliding to.
  void Update(Vector3 player, float turn, float tilt, float zoom,
              const Terrain& terrain, float seconds);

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
  Camera3D camera_ = GameCamera();
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CAMERA_H_
