#ifndef NANOMMO_CLIENT_PLATFORM_FRAME_CLOCK_H_
#define NANOMMO_CLIENT_PLATFORM_FRAME_CLOCK_H_

namespace nanommo {

/// Holds the average frame rate at `rate` with raylib's SetTargetFPS(), which
/// sleeps for the rest of a frame. A sleep ends up to 5 ms late, depending on
/// the load of the computer. Frames of a fixed length would each be longer by
/// that, so each frame ends at a multiple of the period instead.
///
/// ```
///  due      |----------------|----------------|----------------|
///  frame    |--work--|-sleep---|-work--|-sleep--|--work--|-sleep-|
///                            ^^ late, taken off the next target
/// ```
class FrameClock {
 public:
  explicit FrameClock(double rate) : period_(1.0 / rate) {}

  /// Target in frames per second for the frame that began at `began`, in
  /// seconds. A frame longer than two periods starts the multiples again.
  int TargetFor(double began);

 private:
  double period_;
  double due_ = 0.0;
};

/// Asks macOS to end the sleeps of the calling thread within 2 ms, which it
/// delays by up to 5 ms to wake several threads at once. Empty on other
/// systems.
void WakeSooner();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_FRAME_CLOCK_H_
