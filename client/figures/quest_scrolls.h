#ifndef NANOMMO_CLIENT_FIGURES_QUEST_SCROLLS_H_
#define NANOMMO_CLIENT_FIGURES_QUEST_SCROLLS_H_

#include <functional>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/glint.h"
#include "client/figures/held_pass.h"
#include "client/render/triangles.h"
#include "client/render/uniforms.h"
#include "client/scenery/flames.h"

namespace nanommo {

/// The mark over an NPC with a quest, in the world. It keeps the direction that
/// the NPC stands in, as Figure::bearing has it.
struct QuestScroll {
  /// The middle of its foot.
  Vector3 at{};
  float yaw = 0.0f;
  /// For a quest to turn in. One to take is rolled up.
  bool open = false;
  /// Progress of the glint over it, [0, 1], or below 0 without one.
  float glint = -1.0f;
  /// Of its full size, [0, 1].
  float size = 1.0f;
};

/// One for each NPC marked with '!' or '?'. `seconds` moves them up and down.
std::vector<QuestScroll> ScrollsOver(const std::vector<Figure>& figures,
                                     float seconds);

/// Leaves out those far from the lens and shrinks those that are about to reach
/// it, which would fill the picture.
std::vector<QuestScroll> ScrollsInView(const std::vector<Figure>& figures,
                                       float seconds, Vector3 lens);

/// The light that it gives off.
Halo GlowOf(const QuestScroll& scroll);

/// Draws them with one mesh for each of the two.
class QuestScrolls {
 public:
  using Filter = std::function<bool(Vector3)>;

  /// Meters around the middle of a scroll.
  static constexpr float kReach = 0.6f;

  /// `surface` is that of RendererPrograms.
  explicit QuestScrolls(const Uniforms& surface);
  ~QuestScrolls();

  QuestScrolls(const QuestScrolls&) = delete;
  QuestScrolls& operator=(const QuestScrolls&) = delete;

  HeldPass::Work Draw(const std::vector<QuestScroll>& scrolls,
                      const Filter& shown) const;

  HeldPass::Work DrawGlints(const std::vector<QuestScroll>& scrolls,
                            const Camera3D& camera, const Filter& shown) const;

 private:
  const Uniforms& surface_;
  Mesh closed_;
  Mesh open_;
  Glint glint_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_QUEST_SCROLLS_H_
