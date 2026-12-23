#ifndef NANOMMO_CLIENT_RENDER_POSTPROCESS_H_
#define NANOMMO_CLIENT_RENDER_POSTPROCESS_H_

#include <array>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// RGBA16F render target. `sampled` attaches the depth as a texture.
RenderTexture2D LoadFrame(int width, int height, bool sampled = false);

/// Post-processing from the HDR scene to the screen.
///
/// ```
///   Begin(), Renderer::Draw(), End()
///     |
///     v
///   frame_ RGBA16F ----+---> bright.frag ---> halves_[0] .. halves_[4]
///   heat_  RGBA8       |                      RGBA16F, 1/2 to 1/32 size
///     |                |                      downsampled, then upsampled and
///     |                |                      added with spread.frag
///     |                |                              |
///     |                +---> shafts.frag ---> shafts_ |
///     |                                      RGBA16F, |
///     |                                      1/4 size |
///     v                                         |     |
///   combine.frag <------------------------------+-----+
///     | heat distortion, bloom, shafts, color grade, style in finish.glsl
///     v
///   picture_ RGBA8 ---> fxaa.frag ---> screen, or the target of DrawOnto()
/// ```
///
/// Without FXAA, combine.frag draws to the screen directly.
class PostProcess {
 public:
  PostProcess();
  ~PostProcess();

  PostProcess(const PostProcess&) = delete;
  PostProcess& operator=(const PostProcess&) = delete;

  void Reshade();

  void Begin(const GraphicsSettings& graphics);
  /// Size in pixels.
  void Begin(const GraphicsSettings& graphics, int width, int height);
  void End();

  /// Projects the sun for the shafts. Also takes bloom and grade parameters.
  void set_sun(const Camera3D& camera, const Atmosphere& atmosphere);
  /// Renderer::Aloft(). Outlines reach further from above.
  void set_aloft(float aloft) { aloft_ = aloft; }

  /// Strength of a heavy hit, [0, 1].
  void set_jolt(float jolt) { jolt_ = jolt; }

  /// Impact frame in two tones. `strength` is in [0, 1].
  void set_flash(Color light, Color dark, float strength) {
    flash_light_ = light;
    flash_dark_ = dark;
    flash_ = strength;
  }

  /// Wireframe mode. The style is skipped where wires stand alone.
  void set_wires(const Wires& wires) { wires_ = wires; }

  /// Framebuffer of the distortion map. Shares the depth buffer of the frame.
  unsigned int heat() const { return heat_.id; }

  /// Blurs and darkens the screen behind a menu. `veil` is in [0, 1], `until`
  /// the right edge as a fraction of the width.
  void set_veil(float veil, float until = 1.0f) {
    veil_ = veil;
    veil_until_ = until;
  }

  void Draw();
  /// Draws to a render texture instead of the screen, for films.
  void DrawOnto(const RenderTexture2D& into);

 private:
  static constexpr int kHalves = 5;

  void Resize(int width, int height);
  void Show(const RenderTexture2D* into);
  void Bloom();
  void Shafts();
  bool shafts_on() const;
  void Combine(float width, float height);
  /// Sets the uniforms of the style in finish.glsl.
  void Finish();
  void Veil(float width, float height);

  Shader bright_;
  Shader spread_;
  Shader combine_;
  Shader fxaa_;
  Shader shafts_shader_;
  GraphicsSettings graphics_;
  RenderTexture2D frame_{};
  std::array<RenderTexture2D, kHalves> halves_{};
  RenderTexture2D shafts_{};
  /// Screen position in [0, 1], y up. A black shaft_light_ disables the shafts.
  Vector2 sun_{0.5f, 0.5f};
  float aloft_ = 0.0f;
  std::array<float, 3> shaft_light_{};
  float bloom_ = 0.25f;
  float soft_bloom_ = 0.0f;
  float bloom_reach_ = 1.0f;
  std::array<float, 3> lift_ = {0.0f, 0.0f, 0.0f};
  std::array<float, 3> gamma_ = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> gain_ = {1.0f, 1.0f, 1.0f};
  /// Ink::kKey, with the print strength of the land in the last component.
  std::array<float, 4> line_ink_ = {};
  float vibrance_ = 0.0f;
  float contrast_ = 0.0f;
  float jolt_ = 0.0f;
  float flash_ = 0.0f;
  Color flash_light_ = WHITE;
  Color flash_dark_ = BLACK;
  Wires wires_;
  Camera3D camera_{};
  /// Whether frame_ has a depth texture, needed by Style::finishes().
  bool sampled_ = false;
  float veil_ = 0.0f;
  float veil_until_ = 1.0f;
  RenderTexture2D picture_{};
  /// Offset direction in RG, strength in B. A is the kind, heat or shock wave.
  RenderTexture2D heat_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_POSTPROCESS_H_
