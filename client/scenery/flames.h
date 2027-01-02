#ifndef NANOMMO_CLIENT_SCENERY_FLAMES_H_
#define NANOMMO_CLIENT_SCENERY_FLAMES_H_

#include <vector>

#include <raylib.h>

#include "client/figures/strokes.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// Of burning wood and of whom a fire burns.
inline constexpr Color kFireColor = {255, 140, 40, 255};

/// A fire that stands in one place. Meters.
struct Flame {
  Vector3 at{};
  float tall = 1.0f;
  /// Radius of the foot. The flame of a candle has 0 and ends in a point.
  float wide = 0.0f;
  Color color = kFireColor;
  /// How much of it burns, from 0 to 1.
  float left = 1.0f;
};

/// Light around something that shines, such as a quest's scroll, with motes
/// that rise out of it. It faces the camera, from behind what it is around.
struct Halo {
  /// The middle of what shines.
  Vector3 at{};
  /// Meters from the middle to the end.
  Vector3 along{};
  /// Meters from it to where the light ends.
  float reach = 0.0f;
  Color color = WHITE;
};

/// The fires of a frame, in the flame style of `strokes.frag` that the skills
/// use. Each one is a strip that faces the camera, and noise that runs up the
/// strip parts it into tongues toward the top.
///
/// ```
///      )  (
///     ( )( )     the alpha falls from 1 at the foot to 0.1 at the top
///    (      )
///     \____/     Flame.wide
/// ```
class Fires {
 public:
  /// Forgets the fires of the last frame. Time in seconds. Fires that are
  /// drawn `over_outlines` hide the ones behind them, which a picture without
  /// the mask of the outlines leaves out.
  void Start(const Camera3D& camera, float clock, bool over_outlines = true);

  /// Burns out of step with fires in other places.
  void Add(const Flame& flame);
  void AddHalo(const Halo& halo);

  /// Inside BeginMode3D and after the opaque scenery.
  void Draw(const Atmosphere& atmosphere);

  int triangles() const { return strokes_.triangles(); }

  /// To the right of the picture, level with the ground, and to the camera.
  Vector3 right() const { return right_; }
  Vector3 toward() const { return toward_; }

 private:
  Strokes strokes_;
  Vector3 right_{};
  Vector3 toward_{};
  float clock_ = 0.0f;
  bool over_outlines_ = true;
};

/// Lights of the flames at full strength, at night.
std::vector<PointLight> FlameLights(const std::vector<Flame>& flames);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FLAMES_H_
