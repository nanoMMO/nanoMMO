#ifndef NANOMMO_CLIENT_RENDER_WIRES_H_
#define NANOMMO_CLIENT_RENDER_WIRES_H_

#include <optional>

#include <raylib.h>

namespace nanommo {

/// The world as it is, with each triangle's edges over it, or as its edges.
enum class WireLook { kPicture, kOver, kAlone };

/// The view for nerds. A change of look goes out over the ground as a wave,
/// from where it was asked for.
class Wires {
 public:
  /// In meters, how far a wave goes before the whole world has its look.
  static constexpr float kReach = 320.0f;

  /// From a place on the ground, by its x and z.
  void Turn(WireLook look, Vector2 from);

  void Update(float seconds);

  /// The picture at once, without a wave.
  void Reset() { *this = Wires(); }

  /// What the world turns to, or has turned to.
  WireLook look() const { return look_; }

  /// In meters, or std::nullopt once the wave has gone by.
  std::optional<float> reach() const;

  /// For a shader that includes wires.glsl. The frame is pixels high.
  void Shade(Shader shader, int pixels) const;

 private:
  WireLook look_ = WireLook::kPicture;
  WireLook before_ = WireLook::kPicture;
  Vector2 from_{0.0f, 0.0f};
  /// In seconds since Turn, or std::nullopt without a wave on its way.
  std::optional<float> since_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_WIRES_H_
