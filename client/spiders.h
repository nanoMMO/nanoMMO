#ifndef NANOMMO_CLIENT_SPIDERS_H_
#define NANOMMO_CLIENT_SPIDERS_H_

#include <raylib.h>

#include <vector>

#include "client/animator.h"
#include "common/spider/body.h"

namespace nanommo {

/// A piece of a spider as the renderer draws it: a ball, which is the unit
/// sphere, or a limb, which is the unit cylinder from y = 0 to 1, each moved
/// into the world by its transform.
struct SpiderPart {
  Matrix transform;
  bool ball = true;
  Color color = WHITE;
};

/// The game's spiders, drawn from MuJoCo's bodies.
class Spiders {
 public:
  /// A spider in the game is five times the size it was trained at, about
  /// 2.8 m across.
  static constexpr float kScale = 5.0f;

  Spiders();

  /// The pieces of a spider's body, on the ground at the figure's position
  /// and facing its way, in the figure's colour.
  std::vector<SpiderPart> Parts(const Figure& figure) const;

 private:
  /// A spider standing still, which all of them are drawn as.
  SpiderBody standing_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SPIDERS_H_
