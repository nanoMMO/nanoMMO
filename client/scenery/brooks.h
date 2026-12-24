#ifndef NANOMMO_CLIENT_SCENERY_BROOKS_H_
#define NANOMMO_CLIENT_SCENERY_BROOKS_H_

#include <vector>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

class Survey;

/// A shallow stream from where the fall of a floating island lands to the
/// nearest water. It's drawn, and leaves the ground that bodies stand on alone.
///
/// ```
///   fall
///    :  pool
///   \_/`--.
///          `--.____.--.   over the ground, round trees, houses and rocks
///                      `--.____ sea, lake or river
/// ```
struct Brook {
  struct Step {
    /// On the ground, in the middle.
    Vector3 at{};
    /// The way it runs, a meter long.
    Vector2 way{1.0f, 0.0f};
    /// Meters to the left and the right bank.
    float left = 0.0f;
    float right = 0.0f;
  };

  /// Half a meter apart.
  std::vector<Step> steps;

  /// Meters from a place to the nearer bank, negative in the water. A place
  /// further than `far` may get any number above that.
  float Away(float x, float z, float far) const;
};

/// One for each fall over dry ground that finds a way down to water.
std::vector<Brook> BrooksOf(const Terrain& terrain, const Survey& survey);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BROOKS_H_
