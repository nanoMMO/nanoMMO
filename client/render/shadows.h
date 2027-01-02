#ifndef NANOMMO_CLIENT_RENDER_SHADOWS_H_
#define NANOMMO_CLIENT_RENDER_SHADOWS_H_

#include <array>

#include <raylib.h>

#include "client/render/uniforms.h"

namespace nanommo {

/// Unit vector to the sun, with an elevation of at least kShadowSunLowest.
std::array<float, 3> ShadowSun(const std::array<float, 3>& sun);

/// Radians, 27 degrees.
inline constexpr float kShadowSunLowest = 0.4712389f;

/// Meters. Half the width of the shadow map, and how far the middle is ahead of
/// the camera's target.
struct ShadowSpan {
  float reach = 0.0f;
  float ahead = 0.0f;
};

/// Share of the map from the middle where shadows are whole, as in world.frag.
inline constexpr float kShadowWhole = 0.88f;

/// Places the map with the ground at the lower edge of the screen in the whole
/// part, and the rest of it ahead. aspect is the width by the height.
ShadowSpan SpanOf(const Camera3D& camera, float aspect);

/// Directional shadow map around the camera's target, after raylib's example.
class ShadowMap {
 public:
  /// The first unit after those of raylib's materials.
  static constexpr int kSlot = 12;

  ShadowMap();
  ~ShadowMap();

  ShadowMap(const ShadowMap&) = delete;
  ShadowMap& operator=(const ShadowMap&) = delete;

  /// False without framebuffer support. The world then has no shadows.
  bool ready() const { return framebuffer_ != 0; }

  /// Redirects drawing to the map.
  void Begin(const Camera3D& camera, const std::array<float, 3>& sun);

  /// Restores the previous framebuffer.
  void End();

  /// World to clip space of the map.
  const Matrix& light() const { return light_; }

  /// Whether a sphere of `reach` meters overlaps the map.
  bool Covers(Vector3 at, float reach) const;

  /// Sets the uniforms. A strength of 1 removes all direct sunlight.
  void Shade(const Uniforms& shader, float strength) const;

 private:
  int size_ = 0;
  float reach_ = 0.0f;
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
