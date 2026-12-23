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
#include "common/terrain/blight.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Color of the ground or the turf on it.
using GroundColors = std::function<Color(float x, float z)>;

/// Cells over the ground on a grid of the land, with level tops in steps of
/// kBlightStep meters.
std::vector<Cuboid> Overrun(const Terrain& terrain, const Blighted& patch,
                            const GroundColors& colors);

inline constexpr float kBlightPitch = 0.25f;
inline constexpr float kBlightStep = 0.05f;

/// Slats of fog over a patch, about waist high, for slats.vert.
Mesh FogOver(const Terrain& terrain, const Blighted& patch);

/// Draws the patches in a land and removes the grass from under their cells.
class Blight {
 public:
  /// Squares of a pitch along a side of a patch's map.
  static constexpr int kSide = 64;
  /// Patches with grass cut at a time.
  static constexpr int kMaps = 2;

  Blight() = default;
  ~Blight();

  Blight(const Blight&) = delete;
  Blight& operator=(const Blight&) = delete;

  void Forget();

  /// Eases the growth between updates of the server.
  void Update(float seconds, const Terrain& terrain,
              std::span<const Blighted> patches, const GroundColors& colors);

  /// For the patches in view. Returns the number of triangles.
  int Draw(Shader shader,
           const std::function<bool(const BoundingBox&)>& shown) const;

  /// The fog over the patches in view, blended and without depth writes.
  /// Returns the number of draws.
  int DrawFog(Shader shader,
              const std::function<bool(const BoundingBox&)>& shown) const;

  bool empty() const { return patches_.empty(); }

  /// Whether a plant at a place is covered or cut.
  bool Covers(float x, float z) const;

  /// Sets the maps for grass.vert. Red is the height left of the grass and
  /// green the growth at which a square is cut.
  void Shade(Shader shader) const;

 private:
  struct Patch {
    Blighted at;
    Mesh mesh{};
    BoundingBox box{};
    /// Slats of fog. Empty for a patch without it.
    Mesh fog{};
    float grown = 0.0f;
    unsigned int map = 0;
  };

  static void Unload(Patch& patch);

  std::map<uint32_t, Patch> patches_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_BLIGHT_H_
