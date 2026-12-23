#include "client/platform/frame_clock.h"

#include <algorithm>
#include <cmath>

namespace nanommo {

namespace {

// Frames per second, for a frame that is due already.
constexpr double kFastest = 1000.0;

}  // namespace

int FrameClock::TargetFor(double began) {
  due_ += period_;
  if (due_ < began || due_ > began + 2.0 * period_) {
    due_ = began + period_;
  }
  // Rounded up, since raylib takes whole numbers and a sleep is never short.
  return static_cast<int>(
      std::ceil(std::min(1.0 / std::max(due_ - began, 1e-6), kFastest)));
}

}  // namespace nanommo
