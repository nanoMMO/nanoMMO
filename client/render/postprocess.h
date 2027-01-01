#ifndef NANOMMO_CLIENT_RENDER_POSTPROCESS_H_
#define NANOMMO_CLIENT_RENDER_POSTPROCESS_H_

#include <array>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/program.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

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
/// Without FXAA, combine.frag draws to the screen directly at the full
/// resolution, and a lower one goes through picture_ all the same.
class PostProcess {
 public:
  PostProcess();
  ~PostProcess();

  PostProcess(const PostProcess&) = delete;
  PostProcess& operator=(const PostProcess&) = delete;

  void Reshade();

  /// At the drawing's resolution of the window, which Draw() scales up.
  void Begin(const Drawing& drawing);
  /// Size in pixels.
  void Begin(const Drawing& drawing, int width, int height);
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

  Program bright_;
  Program spread_;
  Program combine_;
  Program fxaa_;
  Program shafts_program_;
  Drawing drawing_;
  RenderTexture2D frame_{};
  std::array<RenderTexture2D, kHalves> halves_{};
  RenderTexture2D shafts_{};
  /// Screen position in [0, 1], y up. A black shaft_light_ disables the shafts.
  Vector2 sun_{0.5f, 0.5f};
  float aloft_ = 0.0f;
  std::array<float, 3> shaft_light_{};
  float jolt_ = 0.0f;
  float flash_ = 0.0f;
  Color flash_light_ = WHITE;
  Color flash_dark_ = BLACK;
  Wires wires_;
  /// Of set_sun().
  Camera3D camera_{};
  Atmosphere atmosphere_;
  RenderTexture2D picture_{};
  /// Offset direction in RG, strength in B. A is the kind, heat or shock wave.
  RenderTexture2D heat_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_POSTPROCESS_H_
