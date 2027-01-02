#ifndef NANOMMO_CLIENT_SCENERY_BROOKS_H_
#define NANOMMO_CLIENT_SCENERY_BROOKS_H_

#include <vector>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

class Survey;

/// The water in a Basin of the land, and the shallow stream from there to the
/// nearest sea, lake or river. Bodies stand on the ground under both.
///
/// ```
///   fall
///    :  pool
///   \_/`--.
///          `--.____.--.   over the ground, round trees, houses and rocks
///                      `--.____ sea, lake or river
/// ```
struct Brook {
  /// Meters from the banks of a pool to the water, under the start of the
  /// brook.
  static constexpr float kFull = 0.07f;

  struct Step {
    /// On the ground, in the middle.
    Vector3 at{};
    /// The way it runs, a meter long.
    Vector2 way{1.0f, 0.0f};
    /// Meters to the left and the right bank.
    float left = 0.0f;
    float right = 0.0f;
  };

  struct Pool {
    /// On the water, in the middle.
    Vector3 at{};
    float radius = 0.0f;
  };

  /// Index into SkyIslands::streams() of the land.
  int stream = 0;
  Pool pool;
  /// Half a meter apart, from the middle of the pool.
  std::vector<Step> steps;

  /// Meters from a place to the nearer bank, negative in the water. A place
  /// further than `far` may get any number above that.
  float Away(float x, float z, float far) const;
};

/// One for each fall over dry ground that finds a way down to water.
std::vector<Brook> BrooksOf(const Terrain& terrain, const Survey& survey);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BROOKS_H_
