#ifndef NANOMMO_CLIENT_SCENERY_SEA_H_
#define NANOMMO_CLIENT_SCENERY_SEA_H_

#include <optional>
#include <span>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/wake.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A bubble on lava or ooze, which swells for most of its round and bursts at
/// the end of it.
struct Bubble {
  /// Where its middle is, across and along.
  float x = 0.0f;
  float z = 0.0f;
  /// In metres, how wide it gets before it bursts.
  float size = 0.0f;
  /// In seconds, how long its round is, and how long since it last burst.
  float round = 0.0f;
  float since = 0.0f;
};

/// Bubbles rise in squares of this many metres a side, one at most to each.
inline constexpr float kBubbleSpacing = 4.0f;

/// The bubble of the square that many squares across and along, a number of
/// seconds in, if it's one of the share of squares that bubble. The sea's
/// shader works them out the same way, so the sparks of a burst can fly from
/// where the shader draws it.
std::optional<Bubble> BubbleIn(int across, int along, float share,
                               float seconds);

/// The sea around a land, in the land's look, which moves on its own.
class Sea {
 public:
  Sea(const Terrain& terrain, const Look& look);
  ~Sea();

  Sea(const Sea&) = delete;
  Sea& operator=(const Sea&) = delete;

  /// Draws it as it is a number of seconds in, lit like the world. A sea
  /// that shimmers with heat also draws where it does into the heat
  /// framebuffer, unless it's 0, which shares the depth of the frame it's
  /// drawn in. Rings spread on it from the ripples, as many as the wake keeps.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere, float seconds,
            unsigned int heat = 0, std::span<const Ripple> ripples = {}) const;

  int triangles() const { return model_.meshes[0].triangleCount; }

 private:
  Shader shader_;
  /// How much the air over it shimmers, from the land's look.
  float haze_ = 0.0f;
  Model model_;
  /// The ground's height at each corner of its cells.
  Texture2D ground_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SEA_H_
