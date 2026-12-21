#ifndef NANOMMO_CLIENT_RENDER_SHADOWS_H_
#define NANOMMO_CLIENT_RENDER_SHADOWS_H_

#include <array>

#include <raylib.h>

namespace nanommo {

/// The unit way to the sun, lifted to kShadowSunLowest.
std::array<float, 3> ShadowSun(const std::array<float, 3>& sun);

/// In radians, 27°.
inline constexpr float kShadowSunLowest = 0.4712389f;

/// raylib's shadow map example, for a square around what the camera looks at.
class ShadowMap {
 public:
  /// Past the twelve units raylib binds a material's maps to.
  static constexpr int kSlot = 12;

  ShadowMap();
  ~ShadowMap();

  ShadowMap(const ShadowMap&) = delete;
  ShadowMap& operator=(const ShadowMap&) = delete;

  /// The GPU may give no framebuffer, and the world goes without shadows.
  bool ready() const { return framebuffer_ != 0; }

  /// Until End, draws go into the map.
  void Begin(const Camera3D& camera, const std::array<float, 3>& sun);

  /// Goes back to drawing where Begin found us.
  void End();

  /// From the world to the map, with x and y from -1 to 1.
  const Matrix& light() const { return light_; }

  /// The reach is in meters round the point.
  bool Covers(Vector3 at, float reach) const;

  /// From 0 to 1, where the shadows take all of the sun's light.
  void Shade(Shader shader, float strength) const;

  static void Cast(Shader shader, bool casting);

 private:
  int size_ = 0;
  unsigned int framebuffer_ = 0;
  unsigned int depth_ = 0;
  Matrix light_;
  Vector3 toward_ = {0.0f, 1.0f, 0.0f};
  unsigned int outer_ = 0;
  int outer_width_ = 0;
  int outer_height_ = 0;
  Matrix outer_view_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SHADOWS_H_
