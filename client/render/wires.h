#ifndef NANOMMO_CLIENT_RENDER_WIRES_H_
#define NANOMMO_CLIENT_RENDER_WIRES_H_

#include <optional>

#include <raylib.h>

#include "client/render/uniforms.h"

namespace nanommo {

/// Standard rendering, wireframe over it, or wireframe alone.
enum class WireLook { kPicture, kOver, kAlone };

/// Wireframe mode. A change spreads as a circular wave over the ground.
class Wires {
 public:
  /// Radius in meters after which the whole world has the new mode.
  static constexpr float kReach = 320.0f;

  /// Starts a wave at `from`, in world x and z.
  void Turn(WireLook look, Vector2 from);

  /// Starts a wave from kReach back to `to`, which leaves kPicture behind it.
  /// The way back takes as long as the way out.
  void Recall(Vector2 to);

  void Update(float seconds);

  /// Back to kPicture, without a wave.
  void Reset() { *this = Wires(); }

  /// Target mode of the current wave.
  WireLook look() const { return look_; }

  /// Radius of the wave in meters, or nullopt if there is none.
  std::optional<float> reach() const;

  /// Sets the uniforms of wires.glsl. `pixels` is the frame's height.
  void Shade(const Uniforms& shader, int pixels) const;

 private:
  WireLook look_ = WireLook::kPicture;
  WireLook before_ = WireLook::kPicture;
  Vector2 from_{0.0f, 0.0f};
  /// Seconds since Turn(), or nullopt.
  std::optional<float> since_;
  /// On the way back, where since_ counts down.
  bool back_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_WIRES_H_
