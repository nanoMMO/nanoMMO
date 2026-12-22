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
  /// From its middle to its right-hand edge, looking out.
  Vector3 across;
};

/// The streams of the land's falls, from the hills' tops into their pools.
class Falls {
 public:
  /// In m/s, which clears the lip and stays short of the notch's mouth.
  static constexpr float kLeaving = 2.0f;

  Falls(const Terrain& terrain, const Look& look);
  ~Falls();

  Falls(const Falls&) = delete;
  Falls& operator=(const Falls&) = delete;

  /// Draw them after the sea, whose depth hides what falls under it.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere,
            float seconds) const;

  const std::vector<Plunge>& plunges() const { return plunges_; }
  int triangles() const;

  Shader shader() const { return shader_; }

 private:
  Shader shader_;
  Model model_{};
  bool built_ = false;
  std::vector<Plunge> plunges_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FALLS_H_
