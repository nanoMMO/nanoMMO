#ifndef NANOMMO_CLIENT_RENDER_SKILL_PREVIEW_H_
#define NANOMMO_CLIENT_RENDER_SKILL_PREVIEW_H_

#include <cstdint>
#include <optional>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/fx.h"
#include "client/net/rehearsal.h"
#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "common/content/content.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Plays a skill over and over, by the player on a skeleton.
///
/// ```
///   Rehearsal --World--> Animator --Figures--> Fx --DrawPreview()--> sheet_
/// ```
class SkillPreview {
 public:
  /// Width over height.
  static constexpr float kShape = 1.6f;

  explicit SkillPreview(const Content& content);

  /// Another skill starts from the beginning. Without one, 0, the two stand.
  void Show(uint32_t skill);

  /// Seconds into the skill, or nullopt between two takes.
  std::optional<float> playing() const { return playing_; }

  /// To a texture of `width` pixels. Call it before the frame.
  void Render(const Renderer& renderer, float seconds, int width);

  /// Upside down, as OpenGL has it. Render() comes before it.
  Texture2D texture() const { return sheet_->texture(); }

 private:
  void Begin();

  Terrain ground_;
  Rehearsal rehearsal_;
  Animator animator_;
  Fx fx_;
  std::optional<Offscreen> sheet_;
  uint32_t skill_ = 0;
  std::optional<float> playing_;
  /// Seconds since the skill and the effects were over.
  float rested_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SKILL_PREVIEW_H_
