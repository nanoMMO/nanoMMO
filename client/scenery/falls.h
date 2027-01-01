#ifndef NANOMMO_CLIENT_SCENERY_FALLS_H_
#define NANOMMO_CLIENT_SCENERY_FALLS_H_

#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/depth_layer.h"
#include "client/render/parting.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/brooks.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where a fall lands, in water at the sea's level or on the ground.
struct Plunge {
  Vector3 at;
  /// From its middle to its right-hand edge, looking out.
  Vector3 across;
};

/// The streams of the land's falls, from the hills' tops into their pools, and
/// those of the floating islands with the brooks they feed. A fall is a closed
/// body of water:
///
/// ```
///   _______
///          `-.      kLeaving rounds the lip
///             \     strands and clumps surge
///              |    along its normals
///              |
///             / \   spreads into foam over the water it lands in
/// ```
class Falls {
 public:
  /// Speed at the lip in m/s. Its square over gravity is the curve's radius,
  /// 1 m here.
  static constexpr float kLeaving = 3.2f;

  Falls(ProgramPool& programs, const Terrain& terrain, const Look& look,
        std::span<const Brook> brooks = {});
  ~Falls();

  Falls(const Falls&) = delete;
  Falls& operator=(const Falls&) = delete;

  /// Draw them after the sea, whose depth hides what falls under it. With
  /// `gives` and `layer` the falls thin out before the camera as leaves do, and
  /// leave no depth there. The streams stay whole. Returns the number of draws.
  int Draw(const Atmosphere& atmosphere, float seconds,
           const Parting* gives = nullptr, DepthLayer* layer = nullptr) const;
  /// Streams and falls of the floating islands, raised by `lifts`, one for each
  /// island.
  int DrawSky(const Atmosphere& atmosphere, float seconds,
              std::span<const float> lifts, const Parting* gives = nullptr,
              DepthLayer* layer = nullptr) const;

  const std::vector<Plunge>& plunges() const { return plunges_; }
  int triangles() const;

  const Program& program() const { return program_; }

 private:
  struct Sheet {
    Model model{};
    // Around the bodies of its falls, before it's raised.
    std::vector<BoundingBox> boxes;
    int island = 0;
    // Down to the land's water, which doesn't move with the island.
    bool wet = false;
  };
  // The upper end is `lift` over its place, and the lower end `settled` under
  // that.
  struct Raised {
    const Sheet* sheet = nullptr;
    float lift = 0.0f;
    float settled = 0.0f;
  };

  static bool Reached(const Parting& gives, const Raised& raised);

  int Draw(std::span<const Raised> sheets, const Atmosphere& atmosphere,
           float seconds, const Parting* gives, DepthLayer* layer) const;

  Program program_;
  std::optional<Sheet> land_;
  std::vector<Sheet> sky_;
  std::vector<Plunge> plunges_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FALLS_H_
