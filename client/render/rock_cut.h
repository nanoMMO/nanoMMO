#ifndef NANOMMO_CLIENT_RENDER_ROCK_CUT_H_
#define NANOMMO_CLIENT_RENDER_ROCK_CUT_H_

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

/// Which columns of the canyons go while the camera is in the rock behind the
/// player.
///
/// ```
///   ####|            |#####
///   ####|    o . . . . . . .   whole past the player
///   ####|     \      |
///   ####|      \     |         gone up to the player
///   whole,      \    |
///   across the way * |  camera
/// ```
class RockCut {
 public:
  /// The camera is out of the rock.
  RockCut() = default;
  RockCut(const Terrain& terrain, Vector3 eye, Vector3 target);

  bool cuts() const { return inside_ > 0.0f; }
  /// From 0, gone, to 1, whole, for a column with its middle at x, z.
  float Left(float x, float z) const;

 private:
  const Terrain* terrain_ = nullptr;
  Vector2 eye_{};
  /// Toward the player, and how many meters.
  Vector2 way_{};
  float far_ = 0.0f;
  /// From 0 at the edge of the rock to 1 in it.
  float inside_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_ROCK_CUT_H_
