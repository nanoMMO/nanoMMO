#include "client/platform/frame_clock.h"

#include <algorithm>

#include "gtest/gtest.h"

namespace {

constexpr double kPeriod = 1.0 / 60.0;

// Where a frame ends whose work takes `work` and whose sleep ends `late`.
double EndOf(nanommo::FrameClock& clock, double began, double work,
             double late) {
  const double target = 1.0 / clock.TargetFor(began);
  return began + (work < target ? target + late : work);
}

}  // namespace

TEST(FrameClock, KeepsTheRateWithSleepsThatEndLate) {
  nanommo::FrameClock clock(60.0);
  double now = 5.0;
  for (int frame = 0; frame < 600; ++frame) {
    const double late = 0.001 * (1 + frame % 4);
    now = EndOf(clock, now, 0.006, late);
  }
  EXPECT_NEAR(now, 5.0 + 600 * kPeriod, 0.005);
}

TEST(FrameClock, CatchesUpAfterAFrameThatWasTooLong) {
  nanommo::FrameClock clock(60.0);
  double now = EndOf(clock, 0.0, 0.006, 0.0);
  now = EndOf(clock, now, 1.5 * kPeriod, 0.0);
  now = EndOf(clock, now, 0.002, 0.0);
  EXPECT_NEAR(now, 3.0 * kPeriod, 0.0005);
}

TEST(FrameClock, StartsAgainAfterALongPause) {
  nanommo::FrameClock clock(60.0);
  double now = EndOf(clock, 0.0, 2.0, 0.0);
  for (int frame = 0; frame < 3; ++frame) {
    const double next = EndOf(clock, now, 0.002, 0.0);
    EXPECT_GT(next - now, 0.9 * kPeriod);
    now = next;
  }
}

TEST(FrameClock, AsksForAThousandFramesAtMost) {
  nanommo::FrameClock clock(60.0);
  clock.TargetFor(0.0);
  EXPECT_LE(clock.TargetFor(2.0 * kPeriod - 1e-7), 1000);
}
