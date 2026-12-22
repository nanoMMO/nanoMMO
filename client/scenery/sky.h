#ifndef NANOMMO_CLIENT_SCENERY_SKY_H_
#define NANOMMO_CLIENT_SCENERY_SKY_H_

#include <array>
#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"

namespace nanommo {

/// The sky over a land, with its sun and its clouds that drift with the wind.
class Sky {
 public:
  static constexpr int kClouds = 40;
  /// The world's shader can't afford all the clouds' balls for each pixel.
  static constexpr int kShadows = 64;
  /// In m/s.
  static constexpr Vector2 kWind = {2.5f, 1.0f};
  /// How much of the sun a cloud takes, from 0 to 1.
  static constexpr float kShade = 0.45f;
  /// In meters across. A cloud that leaves comes back in at the other side.
  static constexpr float kSpread = 900.0f;

  Sky();
  ~Sky();

  Sky(const Sky&) = delete;
  Sky& operator=(const Sky&) = delete;

  void Reshade();

  /// The same clouds for the same seed.
  void Gather(uint32_t seed);

  /// Call it first in BeginMode3D.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere,
            float seconds) const;

  Shader dome_shader() const { return dome_shader_; }
  Shader cloud_shader() const { return cloud_shader_; }

  /// The middle's x and z, the height and the width of the clouds' balls that
  /// shade the land, or a width of 0 for none.
  std::array<Vector4, kShadows> Shadows(const Camera3D& camera,
                                        const Atmosphere& atmosphere,
                                        float seconds) const;

  void Shade(Shader shader, const Camera3D& camera,
             const Atmosphere& atmosphere, float seconds) const;

 private:
  /// In meters from the cloud's middle.
  struct Puff {
    Vector3 offset;
    Vector3 size;
  };
  struct Cloud {
    Vector2 at;
    float height = 0.0f;
    float rank = 0.0f;
    std::vector<Puff> puffs;
  };

  Vector2 Blown(const Cloud& cloud, const Camera3D& camera,
                float seconds) const;

  std::vector<Cloud> clouds_;
  Shader dome_shader_;
  Shader cloud_shader_;
  Model dome_;
  Model puff_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SKY_H_
