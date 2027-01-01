#ifndef NANOMMO_CLIENT_SCENERY_BLIGHT_H_
#define NANOMMO_CLIENT_SCENERY_BLIGHT_H_

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/cells.h"
#include "client/render/mesh_pass.h"
#include "client/render/uniforms.h"
#include "common/terrain/blight.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Side of the smallest cells on the ground, and a step of their level tops.
/// Meters.
inline constexpr float kBlightPitch = 0.25f;
inline constexpr float kBlightStep = 0.125f;

/// Cells of 1, 2 and 4 pitches on a grid of the land, over the squares that
/// hurt. A patch with fog has loose cubes over it.
std::vector<Cuboid> Overrun(const Terrain& terrain, const Blighted& patch);

/// RGBA by square of the patch's map. Red is the height left of the grass and
/// green the growth at which it's cut.
std::vector<uint8_t> GrassLeft(const Blighted& patch);

/// Draws the patches in a land and removes the grass from under their cells.
class Blight {
 public:
  /// Squares of a pitch along a side of a patch's map.
  static constexpr int kSide = 64;
  /// Patches with grass cut at a time.
  static constexpr int kMaps = 8;

  Blight() = default;
  ~Blight();

  Blight(const Blight&) = delete;
  Blight& operator=(const Blight&) = delete;

  void Forget();

  /// Eases the growth between updates of the server.
  void Update(float seconds, const Terrain& terrain,
              std::span<const Blighted> patches);

  /// For the patches in view.
  MeshPass::Work Draw(
      const Uniforms& cells,
      const std::function<bool(const BoundingBox&)>& shown) const;

  bool empty() const { return patches_.empty(); }

  /// Whether a plant at a place is covered or cut.
  bool Covers(float x, float z) const;

  /// Sets the maps of GrassLeft() for grass.vert.
  void Shade(const Uniforms& shader) const;

 private:
  struct Patch {
    Blighted at;
    Mesh mesh{};
    BoundingBox box{};
    float grown = 0.0f;
    /// Its place among the maps, kMaps or more for none.
    int map = -1;
  };

  static void Unload(Patch& patch);

  /// The first map that no patch has. Loads the texture of the maps.
  int FreeMap();

  std::map<uint32_t, Patch> patches_;
  /// kMaps maps, one over the other.
  unsigned int maps_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BLIGHT_H_
