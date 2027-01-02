#ifndef NANOMMO_CLIENT_SCENERY_SEA_H_
#define NANOMMO_CLIENT_SCENERY_SEA_H_

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/glimpse.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "client/scenery/falls.h"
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

/// Whether the sky shows in it. Lava and ooze have a crust there instead.
bool Mirrors(const Liquid& liquid);

/// The liquid of a land, and the waters that it turns into at the seams. Water
/// and lava don't mix, since a dyke is between them. The lava cools down toward
/// their border.
///
/// ```
///   north       this        south
///   -----.  .----------.  .------
///         ><            ><           shares of BlendAt()
///   -----'  '----------'  '------
///        seam          seam
/// ```
struct SeaMix {
  struct Next {
    Liquid liquid;
    /// Of the seam. Meters.
    float z = 0.0f;
  };

  /// The border of lava with water.
  struct Cooling {
    /// Of the deep water, which the crust ends in.
    Color water{};
    float glint = 0.0f;
    float z = 0.0f;
    bool north = false;
  };

  Liquid own;
  std::optional<Next> north;
  std::optional<Next> south;
  std::optional<Cooling> cooling;

  bool mixed() const { return north || south; }
  /// Of the northern water, this land's and the southern one. They add up to 1.
  std::array<float, 3> Shares(float z) const;
  /// The colors and waves at `z`, for what needs a single liquid.
  Liquid At(float z) const;
};
SeaMix SeaMixOf(const Look& look, const Borderland& borderland);

/// Meters from a border with another land over which the waves go down to the
/// still height. They go through a border where the waters mix.
inline constexpr float kStills = 12.0f;

/// How high the waves lift the water over the still height at a place, in y,
/// and how much it slopes toward x and z. sea.vert has the same waves.
Vector3 WaterAt(const Terrain& terrain, const SeaMix& sea, float x, float z,
                float seconds, const Territory& territory = {});

/// The sea around a land, in the land's look. The grid follows the camera and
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
  /// As many as sea.frag has room for.
  static constexpr int kMostPlunges = 4;

  Sea(ProgramPool& programs, const Terrain& terrain, const SeaMix& sea);
  ~Sea();

  Sea(const Sea&) = delete;
  Sea& operator=(const Sea&) = delete;

  /// `wide` adds the sea up to the horizon, for the view from above.
  void set_territory(const Territory& territory, bool wide);

  /// The water foams where those at the same level come in, up to kMostPlunges.
  void set_plunges(std::span<const Plunge> plunges);

  /// Also draws into the heat framebuffer, unless that's 0. The reflection is
  /// a texture of what the camera sees in still water, or 0 for the sky alone.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere, float seconds,
            unsigned int heat = 0, std::span<const Ripple> ripples = {},
            unsigned int reflection = 0, bool underwater = false) const;

  bool mirrors() const { return mirrors_; }

  /// The share of a reflection in what the water shows, in [0, 1], beside the
  /// sky alone. It fades out as less of the water is in sight of `camera`.
  float Reflecting(const Camera3D& camera) const;

  const Program& program() const { return program_; }

  bool InView(Vector3 eye, const Matrix& view_projection, float farthest) const;

  /// Whether there's water where the eye would see the box upside down.
  bool Shows(const BoundingBox& box, Vector3 eye) const;

  int triangles() const { return model_.meshes[0].triangleCount; }

 private:
  void AddRim();
  /// Sets the three liquids of a mixed sea.
  void ShadeMix() const;

  SeaMix sea_;
  Program program_;
  float haze_ = 0.0f;
  float seam_glow_ = 0.0f;
  bool mirrors_ = false;
  /// Of the water in the frame. A pointer, for Draw() to be const.
  std::unique_ptr<Glimpse> glimpse_;
  /// Those of the land, and the part of them in the territory.
  std::vector<BoundingBox> all_waters_;
  std::vector<BoundingBox> waters_;
  Model model_;
  /// Around model_, for the view from above. Of a land with floating islands,
  /// and of the neighbors.
  std::optional<Model> rim_;
  Texture2D ground_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SEA_H_
