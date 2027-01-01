#ifndef NANOMMO_CLIENT_RENDER_GLOW_H_
#define NANOMMO_CLIENT_RENDER_GLOW_H_

#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/plan.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/lamplight.h"

namespace nanommo {

/// Point lights accumulated in a top-down light map around the camera, once per
/// frame. The shading cost per pixel doesn't depend on the number of lights.
class GlowMap {
 public:
  static constexpr int kColorSlot = 13;
  static constexpr int kFromSlot = 14;
  /// Side of the covered square in meters.
  static constexpr float kAcross = 128.0f;

  GlowMap();
  ~GlowMap();

  GlowMap(const GlowMap&) = delete;
  GlowMap& operator=(const GlowMap&) = delete;

  void Reshade();

  /// Visibility tables of static lights. PointLight::sight counts from 1.
  void set_sights(const std::vector<Sight>& sights);

  /// Renders the lights within range. Call before Shade().
  void Cast(const Camera3D& camera, std::span<const PointLight> lights);

  /// Sets the uniforms of a shader with Nearby(), such as world.frag.
  void Shade(const Uniforms& shader) const;

  /// Number of lights in the last Cast().
  int lights() const { return static_cast<int>(places_.size()); }

  const Plan& plan() const { return plan_; }

 private:
  Program program_;
  Plan plan_;
  unsigned int sights_ = 0;
  int sight_rows_ = 0;
  std::vector<Vector4> places_;
  std::vector<Vector4> colors_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GLOW_H_
