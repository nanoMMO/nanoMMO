#ifndef NANOMMO_CLIENT_FIGURES_TRANSITS_H_
#define NANOMMO_CLIENT_FIGURES_TRANSITS_H_

#include <cstdint>
#include <map>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"

namespace nanommo {

class Knots;
class LazyCharacters;
class Weather;

/// The figures on their way into the world and out of it. The server just
/// starts and stops to send them.
///
/// ```
///  comes    0                0.35 s                         1.45 s
///           |- petals gather -|----------- forms -----------|
///
///  leaves   0                                 Animator::kCrumble
///           |- petals scatter, the body crumbles -|
///
///  leaves   0                 Knots::kSwallow
///  by gate  |- drawn into the knot -|
/// ```
///
/// Players come and go in this way. Monsters and NPCs that drop out are gone at
/// once, and a monster that comes back to life forms as a player does.
class Transits {
 public:
  struct Frame {
    /// The camera's.
    Vector3 target{};
    /// [0, 1], how far the loading screen has cleared.
    float clear = 1.0f;
    Knots& knots;
    Weather& weather;
    /// Their coats color the petals of the monsters.
    const LazyCharacters& monsters;
  };

  /// Whether those who come form from petals. Films and previews show them at
  /// once.
  void set_arrivals(bool on) { arrivals_ = on; }

  /// Compares the figures of this frame with those of the last one, and moves
  /// and dissolves those in `now` that are on their way.
  void Follow(const std::vector<Figure>& before, std::vector<Figure>& now,
              const Frame& frame);

  /// Draws the client's player into the closest gate, ahead of the server's
  /// answer, or lets go of them.
  void set_swallowed(const Figure& you, bool swallowed, const Frame& frame);

  void Update(float seconds);

  /// Players that the server doesn't send any more, where they were last seen.
  const std::vector<Figure>& leaving() const { return leaving_; }

  /// Drops all of them in front of another land, whose figures are in place.
  void Clear();

 private:
  struct Swallowed {
    Vector3 knot{};
    Vector3 from{};
    float seconds = 0.0f;
  };

  /// False if no knot is close enough.
  bool Swallow(const Figure& figure, const Frame& frame);
  /// Moves a swallowed figure into the knot.
  void Pull(Figure& figure) const;
  void Arrive(const std::vector<Figure>& before, std::vector<Figure>& now,
              const Frame& frame);

  bool arrivals_ = false;
  /// No figure of the land has been seen yet.
  bool new_land_ = true;
  std::vector<Figure> leaving_;
  /// By Who().
  std::map<uint64_t, Swallowed> swallowed_;
  /// By Who(). Seconds since the petals set off, or 0 behind the loading
  /// screen.
  std::map<uint64_t, float> arriving_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_TRANSITS_H_
