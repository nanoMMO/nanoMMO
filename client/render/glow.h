#ifndef NANOMMO_CLIENT_RENDER_GLOW_H_
#define NANOMMO_CLIENT_RENDER_GLOW_H_

#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/plan.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/lamplight.h"

namespace nanommo {

/// The light of fires, windows and the like round the camera, added up from
/// above once a frame. A shader reads what reaches a place at the same cost for
/// one light as for hundreds.
class GlowMap {
 public:
  static constexpr int kColorSlot = 13;
  static constexpr int kFromSlot = 14;
  /// In meters.
  static constexpr float kAcross = 128.0f;

  GlowMap();
  ~GlowMap();

  GlowMap(const GlowMap&) = delete;
  GlowMap& operator=(const GlowMap&) = delete;

  void Reshade();

  /// What walls leave of still lights, which name theirs from 1 on.
  void set_sights(const std::vector<Sight>& sights);

  /// Adds up the lights near what the camera looks at, for Shade.
  void Cast(const Camera3D& camera, std::span<const PointLight> lights);

  /// For a shader with Nearby in it, such as world.frag.
  void Shade(Shader shader) const;

  /// How many lights the last Cast took.
  int lights() const { return static_cast<int>(places_.size()); }

  const Plan& plan() const { return plan_; }

 private:
  Shader shader_;
  Plan plan_;
  unsigned int sights_ = 0;
  int sight_rows_ = 0;
  std::vector<Vector4> places_;
  std::vector<Vector4> colors_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GLOW_H_
