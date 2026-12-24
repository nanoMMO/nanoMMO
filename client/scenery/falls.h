#ifndef NANOMMO_CLIENT_SCENERY_FALLS_H_
#define NANOMMO_CLIENT_SCENERY_FALLS_H_

#include <optional>
#include <span>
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

/// The streams of the land's falls, from the hills' tops into their pools, and
/// those of the floating islands. A fall is a closed body of water:
///
/// ```
///   _______
///          `-.      kLeaving rounds the lip
///             \
///              |    strands and clumps surge along its normals
///              |
///             / \   spreads into foam over the water it lands in
/// ```
class Falls {
 public:
  /// Speed at the lip in m/s. Its square over gravity is the curve's radius,
  /// 1 m here.
  static constexpr float kLeaving = 3.2f;

  Falls(const Terrain& terrain, const Look& look);
  ~Falls();

  Falls(const Falls&) = delete;
  Falls& operator=(const Falls&) = delete;

  /// Draw them after the sea, whose depth hides what falls under it.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere,
            float seconds) const;
  /// Streams and falls of the floating islands, raised by `lifts`, one for each
  /// island. Returns the number of draws.
  int DrawSky(const Camera3D& camera, const Atmosphere& atmosphere,
              float seconds, std::span<const float> lifts) const;

  const std::vector<Plunge>& plunges() const { return plunges_; }
  int triangles() const;

  Shader shader() const { return shader_; }

 private:
  struct SkySheet {
    Model model{};
    int island = 0;
  };

  void Draw(const Model& sheet, float lift, const Camera3D& camera,
            const Atmosphere& atmosphere, float seconds) const;

  Shader shader_;
  std::optional<Model> land_;
  std::vector<SkySheet> sky_;
  std::vector<Plunge> plunges_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FALLS_H_
