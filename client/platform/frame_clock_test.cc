#include "client/platform/frame_clock.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "gtest/gtest.h"

namespace {

constexpr double kPeriod = 1.0 / 60.0;

double Frame(nanommo::FrameClock& clock, double began, double work,
             double late = 0.0) {
  const double ready = began + work;
  const double at = clock.ShowAt(ready);
  const double shown = at > ready ? at + late : ready;
  clock.Show(shown);
  return shown;
}

}  // namespace

TEST(FrameClock, KeepsTheRateWithWaitsThatEndLate) {
  nanommo::FrameClock clock(60.0);
  double now = Frame(clock, 5.0, 0.006);
  const double began = now;
  for (int frame = 0; frame < 600; ++frame) {
    now = Frame(clock, now, 0.006, 0.001 * (1 + frame % 4));
  }
  EXPECT_NEAR(now, began + 600 * kPeriod, 0.005);
}

TEST(FrameClock, ShowsFramesEvenlyWhoseWorkVaries) {
  nanommo::FrameClock clock(60.0);
  double now = Frame(clock, 5.0, 0.006);
  for (int frame = 0; frame < 100; ++frame) {
    const double next = Frame(clock, now, 0.002 * (1 + frame * 5 % 8));
    EXPECT_NEAR(next - now, kPeriod, 1e-9) << frame;
    now = next;
  }
}

TEST(FrameClock, CatchesUpAfterAFrameThatWasTooLong) {
  nanommo::FrameClock clock(60.0);
  const double began = Frame(clock, 5.0, 0.006);
  double now = Frame(clock, began, 1.5 * kPeriod);
  now = Frame(clock, now, 0.002);
  EXPECT_NEAR(now, began + 2.0 * kPeriod, 1e-9);
}

TEST(FrameClock, StartsAgainAfterALongPause) {
  nanommo::FrameClock clock(60.0);
  double now = Frame(clock, 5.0, 2.0);
  EXPECT_DOUBLE_EQ(clock.now(), now);
  for (int frame = 0; frame < 3; ++frame) {
    const double next = Frame(clock, now, 0.002);
    EXPECT_NEAR(next - now, kPeriod, 1e-9);
    EXPECT_NEAR(clock.step(), kPeriod, 1e-9);
    now = next;
  }
}

TEST(FrameClock, StepsEvenlyThroughUnevenFrames) {
  nanommo::FrameClock clock(60.0);
  double now = Frame(clock, 5.0, 0.006);
  double least = 1.0;
  double most = 0.0;
  for (int frame = 0; frame < 400; ++frame) {
    now = Frame(clock, now, frame % 5 == 0 ? 2.0 * kPeriod : 1.02 * kPeriod);
    if (frame > 20) {
      least = std::min(least, clock.step());
      most = std::max(most, clock.step());
    }
  }
  EXPECT_LT(most - least, 0.15 * kPeriod);
  EXPECT_NEAR(clock.now(), now, kPeriod);
}
