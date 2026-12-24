#ifndef NANOMMO_CLIENT_PLATFORM_FRAME_CLOCK_H_
#define NANOMMO_CLIENT_PLATFORM_FRAME_CLOCK_H_

#include <array>
#include <cstddef>

namespace nanommo {

/// Shows frames at even times, and moves the game by even steps.
///
/// ```
///  due      |----------------|----------------|----------------|
///  frame    |--work--|-wait--|----work-----|-w|--work--|-wait--|
///                          shown            shown            shown
/// ```
///
/// A frame ends at a multiple of the period however long its work took, and one
/// that is late takes the delay off the next.
///
/// The time a frame took is known once it was shown, a frame too late to move
/// by. A step is the average of the last kSteps instead, whose sum keeps up
/// with the time.
class FrameClock {
 public:
  explicit FrameClock(double rate);

  /// When to show a frame whose work ended at `ready`. All times are in
  /// seconds. A frame more than two periods late starts the multiples again.
  double ShowAt(double ready);

  /// Takes the time at which a frame was shown.
  void Show(double at);

  /// What the game moves by in the next frame.
  double step() const { return step_; }

  /// Sum of the steps.
  double now() const { return now_; }

 private:
  static constexpr int kSteps = 8;

  double period_;
  double due_ = 0.0;
  std::array<double, kSteps> took_;
  std::size_t next_ = 0;
  double shown_ = 0.0;
  double step_;
  double now_ = 0.0;
};

/// Asks macOS to end the sleeps of the calling thread within 2 ms, which it
/// delays by up to 5 ms to wake several threads at once. Empty on other
/// systems.
void WakeSooner();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_FRAME_CLOCK_H_
