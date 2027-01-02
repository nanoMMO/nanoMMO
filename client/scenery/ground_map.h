#ifndef NANOMMO_CLIENT_SCENERY_GROUND_MAP_H_
#define NANOMMO_CLIENT_SCENERY_GROUND_MAP_H_

#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/uniforms.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A place on the ground, for the shaders.
struct GroundSpot {
  /// From 0 in the open to 1 with leaves, a roof or a wall all over it.
  float covered = 0.0f;
  /// From 0 to 1, how soon rain gathers on it.
  float puddle = 0.0f;
  /// In meters, at least the sea's.
  float height = 0.0f;
  /// From 0, level with what's round it, to 1 in the bottom of a hollow.
  float hollow = 0.0f;
};

/// The whole land in rows of that many spots across, from the northwest.
/// The meshes are what stands on it, and may have the ground in them.
std::vector<GroundSpot> SpotsOf(const Terrain& terrain,
                                std::span<const Mesh> meshes, int across,
                                const Borderland& borderland = {});

/// The lights in the windows of the meshes, outside of each, at full shine.
std::vector<PointLight> WindowLights(std::span<const Mesh> meshes);

/// The spots in a picture, which stays in one of the GPU's units.
class GroundMap {
 public:
  static constexpr int kSlot = 15;

  GroundMap(const Terrain& terrain, std::span<const Mesh> meshes,
            const Borderland& borderland = {});
  ~GroundMap();

  GroundMap(const GroundMap&) = delete;
  GroundMap& operator=(const GroundMap&) = delete;

  void Bind() const;
  void Shade(const Uniforms& shader) const;

 private:
  float half_size_;
  Vector2 middle_;
  unsigned int texture_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GROUND_MAP_H_
