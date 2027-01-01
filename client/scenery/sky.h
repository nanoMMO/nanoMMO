#ifndef NANOMMO_CLIENT_SCENERY_SKY_H_
#define NANOMMO_CLIENT_SCENERY_SKY_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/plan.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/cumulus.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The sky over a land, with its sun and its clouds that drift with the wind.
class Sky {
 public:
  static constexpr int kClouds = 40;
  static constexpr int kShadows = 64;
  /// The GPU's unit that has where the clouds shade the land.
  static constexpr int kShadeSlot = 11;
  /// In m/s.
  static constexpr Vector2 kWind = {2.5f, 1.0f};
  /// How much of the sun a cloud takes, from 0 to 1.
  static constexpr float kShade = 0.45f;
  /// In meters across. A cloud that leaves comes back in at the other side.
  static constexpr float kSpread = 900.0f;
  /// The most islands that shade the lands. shade.frag has the same.
  static constexpr std::size_t kIslands = 12;

  Sky();
  ~Sky();

  Sky(const Sky&) = delete;
  Sky& operator=(const Sky&) = delete;

  void Reshade();

  /// The same clouds for the same seed, over the floating islands of all lands,
  /// which shade them as well.
  void Gather(uint32_t seed, std::vector<SkyIsland> islands = {});

  /// Call it first in BeginMode3D.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere,
            float seconds) const;

  const Program& dome_program() const { return dome_program_; }
  const Program& cloud_program() const { return cloud_program_; }

  /// The middle's x and z, the height and the radius of the disks that shade
  /// the land for the clouds, or a radius of 0 for none.
  std::array<Vector4, kShadows> Shadows(const Camera3D& camera,
                                        const Atmosphere& atmosphere,
                                        float seconds) const;

  /// Draws where they shade the land, for Shade. Call it once a frame.
  void CastShade(const Camera3D& camera, const Atmosphere& atmosphere,
                 float seconds) const;
  /// For a shader that reads what CastShade drew.
  void Shade(const Uniforms& shader, const Atmosphere& atmosphere) const;

 private:
  /// One of a few models that the clouds share, a meter long.
  struct Shape {
    Model model{};
    std::vector<CloudLobe> shade;
  };
  struct Cloud {
    Vector2 at{};
    /// Of the foot, in meters above the sea.
    float height = 0.0f;
    float rank = 0.0f;
    /// In meters.
    float length = 0.0f;
    /// In radians.
    float turn = 0.0f;
    std::size_t shape = 0;
  };

  Vector2 Blown(const Cloud& cloud, const Camera3D& camera,
                float seconds) const;
  /// Not on a clear day, which spares the map and the reads of it.
  bool Shades(const Atmosphere& atmosphere) const;

  std::vector<Cloud> clouds_;
  std::vector<SkyIsland> islands_;
  /// In meters over the sea, under which the islands shade.
  float shaded_ = 0.0f;
  Program dome_program_;
  Program cloud_program_;
  Program shade_program_;
  /// Drawn into by CastShade, which is const.
  mutable Plan shade_;
  Model dome_;
  std::vector<Shape> shapes_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SKY_H_
