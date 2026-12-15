#ifndef NANOMMO_CLIENT_FIGURES_SPIDERS_H_
#define NANOMMO_CLIENT_FIGURES_SPIDERS_H_

#include <raylib.h>

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "client/figures/animator.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A piece of a spider as the renderer draws it, a ball, which is the unit
/// sphere, or a limb, which is the unit cylinder from y = 0 to 1, each moved
/// into the world by its transform.
struct SpiderPart {
  Matrix transform;
  bool ball = true;
  Color color = WHITE;
};

/// A spider as its legs carry it after its figure, kept from one frame to the
/// next. Its body goes where the server has the figure, and its feet stay
/// planted on the ground until they step.
struct WalkingSpider {
  struct Leg {
    /// The middle of the ball at the foot, in the world.
    Vector3 foot{};
    /// Where the foot set off from, while it swings.
    Vector3 from{};
    /// Where the foot comes down, which is where it stands while it's down.
    Vector3 aim{};
  };
  std::array<Leg, 8> legs;
  /// How many times the Spider's size it is, from its figure's height.
  float size = 1.0f;
  /// Where its figure was a frame ago, and how fast it goes, in metres a
  /// second, smoothed.
  Vector3 last{};
  Vector3 velocity{};
  /// The way the body faces, as a figure's yaw, which follows the figure's at
  /// a spider's pace, and how fast it turns, in radians a second.
  float yaw = 0.0f;
  float turn = 0.0f;
  /// How high the middle of the thorax is in the world, and how far the body
  /// is tipped nose up and to its right, in radians, from the ground under
  /// its feet.
  float height = 0.0f;
  float pitch = 0.0f;
  float roll = 0.0f;
  /// The half of the legs in the air, 0 or 1, or -1 while all eight are down,
  /// the share of the swing done, and the seconds the swing takes.
  int swinging = -1;
  int next = 0;
  float through = 0.0f;
  float swing_time = 0.3f;
  /// How far into a strike it is, reared up and stabbing, each from 0 to 1,
  /// and how far it has collapsed in death.
  float rear = 0.0f;
  float stab = 0.0f;
  float dying = 0.0f;
  bool dead = false;
  bool seen = false;
};

/// The game's spiders, eight-legged monsters whose legs are animated by hand.
/// Half the legs swing while the other half hold the body up, each foot aimed
/// ahead of the body along its way, and the legs bend to reach their feet by
/// inverse kinematics. The body follows the ground under the feet, rears up
/// to strike with its front legs, and folds up when it dies.
class Spiders {
 public:
  /// A spider of height 1, the Spider's, is drawn five times the size of its
  /// model, about 2.8 m across, and a figure of another height scales it, its
  /// strides and its steps' height with it.
  static constexpr float kScale = 5.0f;

  /// Walks the spiders among the figures after their figures, by the seconds
  /// since the last frame, with their feet on the terrain, or on flat ground
  /// at their figure's height without one. A spider whose figure has gone is
  /// forgotten.
  void Update(const std::vector<Figure>& figures, float seconds,
              const Terrain* terrain = nullptr);

  /// How many spiders the last Update walked, and how long it took, in
  /// milliseconds.
  int walking() const { return static_cast<int>(spiders_.size()); }
  float milliseconds() const { return milliseconds_; }

  /// The pieces of a spider's body as its legs have carried it, or standing
  /// at its figure's position and facing its way, on flat ground, before the
  /// first Update that sees it, in the figure's colour.
  std::vector<SpiderPart> Parts(const Figure& figure) const;

 private:
  std::map<uint32_t, WalkingSpider> spiders_;
  float milliseconds_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SPIDERS_H_
