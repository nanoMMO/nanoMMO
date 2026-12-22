#ifndef NANOMMO_CLIENT_RENDER_POSTPROCESS_H_
#define NANOMMO_CLIENT_RENDER_POSTPROCESS_H_

#include <array>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// raylib's LoadRenderTexture with half floats, which go past white. Its depth
/// is a texture where `sampled` asks for one that a shader can read.
RenderTexture2D LoadFrame(int width, int height, bool sampled = false);

/// Takes the drawn world to the screen through the bloom, the shafts and FXAA.
class PostProcess {
 public:
  PostProcess();
  ~PostProcess();

  PostProcess(const PostProcess&) = delete;
  PostProcess& operator=(const PostProcess&) = delete;

  void Reshade();

  void Begin(const GraphicsSettings& graphics);
  /// In pixels, whatever the window's size.
  void Begin(const GraphicsSettings& graphics, int width, int height);
  void End();

  /// Also takes the land's bloom and color grade.
  void set_sun(const Camera3D& camera, const Atmosphere& atmosphere);

  /// From 0 to 1.
  void set_jolt(float jolt) { jolt_ = jolt; }

  /// The view for nerds, which a look's finish leaves alone.
  void set_wires(const Wires& wires) { wires_ = wires; }

  /// For the shimmer over lava, sharing the frame's depth and cleared at Begin.
  unsigned int heat() const { return heat_.id; }

  /// How far the picture goes soft and dark on the screen, from 0 to 1, for a
  /// menu over it.
  /// The second is how far from the left it goes, as a share of the width.
  void set_veil(float veil, float until = 1.0f) {
    veil_ = veil;
    veil_until_ = until;
  }

  void Draw();
  /// Onto a render texture, for a film.
  void DrawOnto(const RenderTexture2D& into);

 private:
  static constexpr int kHalves = 5;

  void Resize(int width, int height);
  void Show(const RenderTexture2D* into);
  void Bloom();
  void Shafts();
  bool shafts_on() const;
  void Combine(float width, float height);
  /// What the look in the settings does to the whole frame.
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
  /// From 0 to 1 across and up, with black for no shafts.
  Vector2 sun_{0.5f, 0.5f};
  std::array<float, 3> shaft_light_{};
  float bloom_ = 0.25f;
  float soft_bloom_ = 0.0f;
  float bloom_reach_ = 1.0f;
  std::array<float, 3> lift_ = {0.0f, 0.0f, 0.0f};
  std::array<float, 3> gamma_ = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> gain_ = {1.0f, 1.0f, 1.0f};
  /// The land's key ink, with 0 last for a land without one.
  std::array<float, 4> line_ink_ = {};
  float vibrance_ = 0.0f;
  float contrast_ = 0.0f;
  float jolt_ = 0.0f;
  Wires wires_;
  Camera3D camera_{};
  /// Whether the frame keeps its depth as a texture, for a look to read.
  bool sampled_ = false;
  float veil_ = 0.0f;
  float veil_until_ = 1.0f;
  RenderTexture2D picture_{};
  /// The way the heat bends the frame, from 0 to 1 each way, and how much.
  RenderTexture2D heat_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_POSTPROCESS_H_
