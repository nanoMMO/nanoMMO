#ifndef NANOMMO_CLIENT_RENDER_POSTPROCESS_H_
#define NANOMMO_CLIENT_RENDER_POSTPROCESS_H_

#include <array>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// What the world goes through on its way to the screen. The renderer draws
/// into a render texture of ours, which lets shaders work on the whole picture,
/// and the GUI goes on top as it is.
class PostProcess {
 public:
  PostProcess();
  ~PostProcess();

  PostProcess(const PostProcess&) = delete;
  PostProcess& operator=(const PostProcess&) = delete;

  void Reshade();

  /// What's drawn from here goes into the frame, until End, and Draw puts it
  /// on the screen as the settings say.
  void Begin(const GraphicsSettings& graphics);
  /// Into a frame of that many pixels, whatever the window's size, as for a
  /// film's.
  void Begin(const GraphicsSettings& graphics, int width, int height);
  void End();

  /// Where the sun is on screen from the camera, and its light, for the light
  /// shafts, which fade out as the sun leaves the screen or goes down, the
  /// bloom of the land's glow, and its colour grade.
  void set_sun(const Camera3D& camera, const Atmosphere& atmosphere);

  /// How hard a heavy blow jolts the frame, from none at 0 to the most at 1,
  /// which darkens its edges and splits its colours apart.
  void set_jolt(float jolt) { jolt_ = jolt; }

  /// The framebuffer that lava draws into how much and which way the air over
  /// it shimmers with the heat, which bends the frame behind it as it goes to
  /// the screen. It shares the frame's depth, and is clear at each Begin.
  unsigned int heat() const { return heat_.id; }

  /// Draws the frame to the screen, with bloom if it's on.
  void Draw();
  /// Draws the frame into the render texture instead, at its size, as for a
  /// film's frame. The passes before the last switch to frames of their own,
  /// so this one picks the render texture itself.
  void DrawOnto(const RenderTexture2D& into);

 private:
  /// The bloom's halves of the frame, each half the size of the one before.
  static constexpr int kHalves = 5;

  void Resize(int width, int height);
  /// Draws the frame to the render texture, or to the screen without one.
  void Show(const RenderTexture2D* into);
  void Bloom();
  void Shafts();
  /// Whether the shafts are on and the sun gives them light.
  bool shafts_on() const;
  /// Draws the frame with the bloom on top, at a width and a height.
  void Combine(float width, float height);

  Shader bright_;
  Shader spread_;
  Shader combine_;
  Shader fxaa_;
  Shader shafts_shader_;
  GraphicsSettings graphics_;
  RenderTexture2D frame_{};
  std::array<RenderTexture2D, kHalves> halves_{};
  /// The light shafts, in a frame a quarter as wide and high, which their
  /// soft streaks lose nothing to.
  RenderTexture2D shafts_{};
  /// The sun on screen, from 0 to 1 across and up, and the light its shafts
  /// add, black when there are none.
  Vector2 sun_{0.5f, 0.5f};
  std::array<float, 3> shaft_light_{};
  /// How much of the bloom goes on the frame, how far short of white a colour
  /// still blooms, and how wide it spreads, from the land's glow.
  float bloom_ = 0.25f;
  float soft_bloom_ = 0.0f;
  float bloom_reach_ = 1.0f;
  /// The land's colour grade, from its atmosphere.
  std::array<float, 3> lift_ = {0.0f, 0.0f, 0.0f};
  std::array<float, 3> gamma_ = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> gain_ = {1.0f, 1.0f, 1.0f};
  float jolt_ = 0.0f;
  /// The frame with its bloom, as the screen would show it, for FXAA.
  RenderTexture2D picture_{};
  /// Which way the heat bends the frame across and up, from 0 to 1 for each
  /// way, and how much, from none to the most, as the frame's size.
  RenderTexture2D heat_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_POSTPROCESS_H_
