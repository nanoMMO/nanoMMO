#ifndef NANOMMO_CLIENT_RENDER_SHADOWS_H_
#define NANOMMO_CLIENT_RENDER_SHADOWS_H_

#include <array>

#include <raylib.h>

namespace nanommo {

/// The way to the sun the shadows are cast from, of unit length. It's the
/// sun's own while the sun is kShadowSunLowest up or higher, and below that
/// the sun's way across the ground, lifted to that height. A low sun would
/// stretch a shadow out to many times what casts it, and the lift keeps the
/// shadows within about twice its height, as games keep them, while the light
/// and the shading of faces still come from the real sun.
std::array<float, 3> ShadowSun(const std::array<float, 3>& sun);

/// In radians, the lowest the sun the shadows are cast from goes, 27°.
inline constexpr float kShadowSunLowest = 0.4712389f;

/// The sun's shadows, cast with a shadow map as raylib's shadow map example
/// casts them. The world near the camera is drawn from the sun into a depth
/// texture, and the world's shader looks its pixels up in it, to find whether
/// something nearer the sun hides them. The map covers a square around what
/// the camera looks at, moved by whole texels, so that the shadows' edges stay
/// where they are in the world as the camera moves.
class ShadowMap {
 public:
  /// The texture unit the map is bound to for the world's shader, past the
  /// twelve that raylib binds a material's maps to.
  static constexpr int kSlot = 12;

  /// Loads the depth texture and the frame buffer it's drawn through, 2048
  /// texels square on a computer, and 1024 in a browser or on a phone.
  ShadowMap();
  ~ShadowMap();

  ShadowMap(const ShadowMap&) = delete;
  ShadowMap& operator=(const ShadowMap&) = delete;

  /// Whether the GPU gave us a frame buffer to draw the map into. Without
  /// one, the world goes without the sun's shadows.
  bool ready() const { return framebuffer_ != 0; }

  /// Starts drawing into the map, from the sun, the way ShadowSun gives,
  /// across the square around what the camera looks at. What's drawn until End
  /// goes into the map, with the world's shaders told they're casting, and End
  /// goes back to what was being drawn into before.
  void Begin(const Camera3D& camera, const std::array<float, 3>& sun);

  /// Sends what was drawn, goes back to drawing where Begin found us, and
  /// binds the map for the world's shader to read.
  void End();

  /// From the world to the sun's view, as Begin last set it up, whose x and y
  /// go from -1 to 1 across the map.
  const Matrix& light() const { return light_; }

  /// Whether something at the point, reaching out from it by the metres, is
  /// in the map's square.
  bool Covers(Vector3 at, float reach) const;

  /// Tells the shader where the map is, how it lies over the world, and how
  /// strong its shadows are, from 0, which leaves the sun's light alone, to
  /// 1, where the shadows take all of it.
  void Shade(Shader shader, float strength) const;

  /// Tells the shader whether it's drawing into the map, where the depth is
  /// what counts, and the colour is left out.
  static void Cast(Shader shader, bool casting);

 private:
  int size_ = 0;
  unsigned int framebuffer_ = 0;
  unsigned int depth_ = 0;
  Matrix light_;
  /// The way to the sun Begin cast the shadows from, for the world's shader
  /// to tell which faces turn away from it.
  Vector3 toward_ = {0.0f, 1.0f, 0.0f};
  /// What Begin found us drawing into, and how, to go back to.
  unsigned int outer_ = 0;
  int outer_width_ = 0;
  int outer_height_ = 0;
  Matrix outer_view_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SHADOWS_H_
