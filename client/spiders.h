#ifndef NANOMMO_CLIENT_SPIDERS_H_
#define NANOMMO_CLIENT_SPIDERS_H_

#include <raylib.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "client/animator.h"
#include "common/spider/body.h"
#include "common/spider/observation.h"
#include "common/spider/walker.h"
#include "hne/core/policy_net.hpp"

namespace nanommo {

/// A piece of a spider as the renderer draws it: a ball, which is the unit
/// sphere, or a limb, which is the unit cylinder from y = 0 to 1, each moved
/// into the world by its transform.
struct SpiderPart {
  Matrix transform;
  bool ball = true;
  Color color = WHITE;
};

/// What a spider is told, to go where its figure goes: the figure's
/// velocity in the game, in metres a second, as speeds in the spider's own
/// frame, and a turn towards the way the figure faces.
SpiderCommand Follow(Vector3 velocity, float facing, float wanted);

/// The game's spiders, drawn from MuJoCo's bodies.
class Spiders {
 public:
  /// A spider in the game is five times the size it was trained at, about
  /// 2.8 m across.
  static constexpr float kScale = 5.0f;
  /// The most spiders that walk at once, the ones nearest the camera. The
  /// rest stand still, which costs the drawing alone.
  static constexpr std::size_t kMostWalking = 8;

  /// Without a policy, in its JSON, all of them stand still.
  explicit Spiders(const std::string& policy_json = "");

  /// Walks the spiders among the figures nearest to `near` towards where
  /// their figures are, by the seconds since the last frame, 50 steps a
  /// second.
  void Update(const std::vector<Figure>& figures, float seconds,
              Vector3 near = {});

  /// How many spiders walked in the last Update, and how long their steps
  /// took, in milliseconds.
  int walking() const { return static_cast<int>(walking_.size()); }
  float milliseconds() const { return milliseconds_; }

  /// The pieces of a spider's body, on the ground at the figure's position
  /// and facing its way, in the figure's colour.
  std::vector<SpiderPart> Parts(const Figure& figure) const;

 private:
  struct Walking {
    std::unique_ptr<SpiderWalker> walker;
    /// The game's yaw of the spider's own heading of zero, which turns the
    /// simulated spider into the game's.
    float offset = 0.0f;
    /// Where its figure was a frame ago, and how fast it's going.
    Vector3 last{};
    Vector3 velocity{};
    float wanted = 0.0f;
    bool dead = false;
    bool seen = false;
  };

  /// A spider standing still, which the ones without a walker are drawn as.
  SpiderBody standing_;
  std::optional<hne::PolicyNet> policy_;
  std::map<uint32_t, Walking> walking_;
  /// The seconds the frames have gone on by that the spiders haven't yet.
  float ahead_ = 0.0f;
  float milliseconds_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SPIDERS_H_
