#ifndef NANOMMO_CLIENT_FIGURES_STREAKS_H_
#define NANOMMO_CLIENT_FIGURES_STREAKS_H_

#include <cstdint>
#include <map>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "common/content/items.h"

namespace nanommo {

struct Canvas;

/// Strokes of ink along the path of a dash, in the color of the cloak, or of
/// the shirt without one, and a cloud of dust behind its start on the ground.
///
/// ```
///   start                       figure
///     ---=====================>    during the dash
///           - -- ====== == -->     after it, dry from the start on
/// ```
class Streaks {
 public:
  explicit Streaks(const ItemTable& items);

  void Update(const std::vector<Figure>& figures, float seconds);

  void Draw(Canvas& canvas) const;

 private:
  struct Path {
    /// Rush::count of the last frame.
    uint32_t count = 0;
    /// At the soles. The first is from the frame before the dash.
    std::vector<Vector3> points;
    Color color = BLANK;
    uint32_t seed = 0;
    /// From the ground.
    bool dusty = false;
    /// Seconds since the start.
    float age = 60.0f;
  };

  Color ColorOf(const Figure& figure) const;

  /// By item id. BLANK for a dyed one.
  std::map<uint32_t, Color> cloaks_;
  /// By player id.
  std::map<uint32_t, Path> paths_;
  uint32_t seeds_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_STREAKS_H_
