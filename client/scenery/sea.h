#ifndef NANOMMO_CLIENT_SCENERY_SEA_H_
#define NANOMMO_CLIENT_SCENERY_SEA_H_

#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/territory.h"
#include "client/scenery/wake.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct Bubble {
  float x = 0.0f;
  float z = 0.0f;
  /// In meters.
  float size = 0.0f;
  /// In seconds, with since counted from the last burst.
  float round = 0.0f;
  float since = 0.0f;
};

/// In meters a side, with one bubble at most to a square.
inline constexpr float kBubbleSpacing = 4.0f;

/// The sea's shader works them out the same way, for a burst's sparks to match.
std::optional<Bubble> BubbleIn(int across, int along, float share,
                               float seconds);

/// Where the land's ground is under the sea, and the open sea round it.
std::vector<BoundingBox> Waters(const Terrain& terrain);

/// Meters from a border with another land over which the waves go down to the
/// still height, where the two seas meet.
inline constexpr float kStills = 12.0f;

/// How high the waves lift the water over its still height at a place, in y,
/// and how much it slopes toward x and z. sea.vert has the same waves.
Vector3 WaterAt(const Terrain& terrain, const Liquid& liquid, float x, float z,
                float seconds, const Territory& territory = {});

/// The sea around a land, in the land's look. Its grid follows the camera and
/// ends at the borders of the land's territory, where the grid of the next sea
/// starts.
///
/// ```
///       o---o---o---o===|       corners past a border move onto it, and
///       |   |   |   |   |       their cells have no area
///       o---o---o---o===|
///            eye        border
/// ```
class Sea {
 public:
  Sea(const Terrain& terrain, const Look& look);
  ~Sea();

  Sea(const Sea&) = delete;
  Sea& operator=(const Sea&) = delete;

  /// `wide` adds the sea up to the horizon, for the view from above.
  void set_territory(const Territory& territory, bool wide);

  /// Also draws into the heat framebuffer, unless that's 0. The reflection is
  /// a texture of what the camera sees in still water, or 0 for the sky alone.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere, float seconds,
            unsigned int heat = 0, std::span<const Ripple> ripples = {},
            unsigned int reflection = 0, bool underwater = false) const;

  /// Lava and ooze have a crust in place of a mirror.
  bool mirrors() const { return mirrors_; }

  Shader shader() const { return shader_; }

  bool InView(Vector3 eye, const Matrix& view_projection, float farthest) const;

  /// Whether there's water where the eye would see the box upside down.
  bool Shows(const BoundingBox& box, Vector3 eye) const;

  int triangles() const { return model_.meshes[0].triangleCount; }

 private:
  void AddRim();

  Shader shader_;
  float haze_ = 0.0f;
  float seam_glow_ = 0.0f;
  bool mirrors_ = false;
  /// Those of the land, and the part of them in its territory.
  std::vector<BoundingBox> all_waters_;
  std::vector<BoundingBox> waters_;
  Model model_;
  /// Around model_, for the view from above. Of a land with floating islands,
  /// and of its neighbors.
  std::optional<Model> rim_;
  Texture2D ground_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SEA_H_
