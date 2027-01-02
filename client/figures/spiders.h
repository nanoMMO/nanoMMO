#ifndef NANOMMO_CLIENT_FIGURES_SPIDERS_H_
#define NANOMMO_CLIENT_FIGURES_SPIDERS_H_

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/triangles.h"
#include "client/scenery/territory.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct SpiderPart {
  enum class Shape {
    /// A unit sphere.
    kBall,
    /// A unit cylinder from y = 0 to 1.
    kLimb,
    /// CarvedSkull().
    kSkull,
    /// As kLimb, narrower at y = 1, with bands.
    kTaper,
    /// About a unit sphere, with x ahead and z up.
    kAbdomen,
  };
  Matrix transform;
  Shape shape = Shape::kBall;
  Color color = WHITE;
  /// From 0 to 1, what shines without light.
  float glow = 0.0f;
};

/// The meshes of the SpiderPart::Shape of the same names.
Triangles SkullFaces();
Triangles TaperFaces();
Triangles AbdomenFaces();

/// The feet stay planted on the ground until they step.
struct WalkingSpider {
  struct Leg {
    Vector3 foot{};
    Vector3 from{};
    Vector3 aim{};
  };
  std::array<Leg, 10> legs;
  /// Those of bones have ten legs, the others eight.
  int count = 8;
  float size = 1.0f;
  /// Of the figure, in meters a second, smoothed.
  Vector3 last{};
  Vector3 velocity{};
  /// As a figure's yaw, with the turn in radians a second.
  float yaw = 0.0f;
  float turn = 0.0f;
  /// The thorax's height, and the tilt in radians.
  float height = 0.0f;
  float pitch = 0.0f;
  float roll = 0.0f;
  /// The half in the air, 0 or 1, or -1 while all are down.
  int swinging = -1;
  int next = 0;
  float through = 0.0f;
  float swing_time = 0.3f;
  /// From 0 to 1.
  float rear = 0.0f;
  float stab = 0.0f;
  /// In a skill, how far the body is over the stance, or under it below 0, and
  /// how far it is turned to the left on planted feet, in radians.
  float heave = 0.0f;
  float twist = 0.0f;
  float dying = 0.0f;
  bool dead = false;
  bool seen = false;
};

/// Spiders whose legs follow their figures by inverse kinematics.
class Spiders {
 public:
  /// A spider of height 1 is about 2.8 m across.
  static constexpr float kScale = 5.0f;

  /// Without a terrain, on flat ground at each figure's height.
  void Update(const std::vector<Figure>& figures, float seconds,
              const Grounds& grounds = {});

  int walking() const { return static_cast<int>(spiders_.size()); }
  float milliseconds() const { return milliseconds_; }

  std::vector<SpiderPart> Parts(const Figure& figure) const;

 private:
  std::map<uint32_t, WalkingSpider> spiders_;
  float milliseconds_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SPIDERS_H_
