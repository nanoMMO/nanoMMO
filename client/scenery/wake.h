#ifndef NANOMMO_CLIENT_SCENERY_WAKE_H_
#define NANOMMO_CLIENT_SCENERY_WAKE_H_

#include <cstdint>
#include <map>
#include <vector>

namespace nanommo {

/// A ring that spreads on the water from where something stepped into it,
/// went through it or stood in it.
struct Ripple {
  /// Where it started, across and along.
  float x = 0.0f;
  float z = 0.0f;
  /// When it started, in seconds on the clock the sea is drawn by.
  float born = 0.0f;
  /// How strong it is, from 0 to 1.
  float strength = 0.0f;
};

/// The rings that whoever wades leaves on the water, one as they step in and
/// one each short way they go, which line up behind them into a wake, with a
/// faint one now and then as they stand. The client works them out from where
/// it draws each figure, so the server knows nothing of them.
class Wake {
 public:
  /// The most rings the sea draws at once, which sea.frag has too.
  static constexpr int kMost = 32;
  /// In seconds, how long a ring spreads before it's gone.
  static constexpr float kLife = 2.4f;

  /// Where a figure is, by a key of its own, and how deep the water is
  /// under it, in metres, 0 or less where it's out of the water, at a time on
  /// the sea's clock.
  void Stir(uint64_t who, float x, float z, float deep, float now);
  /// A ring where something falls into the water, such as a fall's stream.
  void Splash(float x, float z, float strength, float now);
  /// Lets the rings past their time go, and the figures not stirred for a
  /// while, and keeps the newest of those near where we look from.
  void Settle(float now, float eye_x, float eye_z);

  const std::vector<Ripple>& ripples() const { return ripples_; }

 private:
  struct Wader {
    /// Where its last ring started, and when.
    float x = 0.0f;
    float z = 0.0f;
    float last = 0.0f;
    /// When it was last stirred.
    float seen = 0.0f;
  };

  std::map<uint64_t, Wader> waders_;
  std::vector<Ripple> ripples_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_WAKE_H_
