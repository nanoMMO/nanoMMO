#ifndef NANOMMO_CLIENT_SCENERY_FALLS_H_
#define NANOMMO_CLIENT_SCENERY_FALLS_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where a fall's stream lands in its pool, at the sea's level.
struct Plunge {
  Vector3 at;
  /// From its middle to its right-hand edge, looking out, as wide as half
  /// the stream.
  Vector3 across;
};

/// The streams of the land's falls, each a sheet that runs along a gorge on
/// the top of its hill, bends over the lip and falls down the notch cut into
/// the cliff, clear of its back, into its pool,
/// which its shader streaks along the flow in the colours of the land's sea.
class Falls {
 public:
  /// In metres a second, how fast the stream leaves the lip, which with the
  /// pull of the ground sets the curve it falls in, wide enough to round the
  /// bend over the lip and short of the mouth of the notch it falls down.
  static constexpr float kLeaving = 2.0f;

  Falls(const Terrain& terrain, const Look& look);
  ~Falls();

  Falls(const Falls&) = delete;
  Falls& operator=(const Falls&) = delete;

  /// Draws them as they are a number of seconds in, lit like the world, after
  /// the sea, whose depth hides what falls under it.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere,
            float seconds) const;

  const std::vector<Plunge>& plunges() const { return plunges_; }
  int triangles() const;

 private:
  Shader shader_;
  Model model_{};
  bool built_ = false;
  std::vector<Plunge> plunges_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FALLS_H_
