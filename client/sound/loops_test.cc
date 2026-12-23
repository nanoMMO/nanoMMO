#include "client/sound/loops.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <future>  // NOLINT(build/c++11)
#include <thread>  // NOLINT(build/c++11)
#include <vector>

#include "gtest/gtest.h"

#include "client/sound/synth.h"

namespace {

using nanommo::HeardLoop;
using nanommo::Loops;
using nanommo::Samples;

struct Channels {
  Samples left;
  Samples right;
};

Channels Listen(Loops& loops, std::vector<HeardLoop> heard, float seconds) {
  loops.Hear(heard);
  const auto frames = static_cast<std::size_t>(nanommo::SamplesIn(seconds));
  Channels channels{Samples(frames, 0.0f), Samples(frames, 0.0f)};
  loops.Fill(channels.left, channels.right);
  return channels;
}

Samples Ramp(float seconds) {
  Samples ramp(static_cast<std::size_t>(nanommo::SamplesIn(seconds)));
  for (std::size_t i = 0; i < ramp.size(); ++i) {
    ramp[i] = static_cast<float>(i) / static_cast<float>(ramp.size());
  }
  return ramp;
}

}  // namespace

TEST(Loops, CarryThirtyMeters) {
  EXPECT_FLOAT_EQ(nanommo::Carries(0.0f), 1.0f);
  EXPECT_FLOAT_EQ(nanommo::Carries(5.0f), 1.0f);
  EXPECT_NEAR(nanommo::Carries(12.0f), 0.5f, 0.01f);
  EXPECT_FLOAT_EQ(nanommo::Carries(30.0f), 0.0f);
  EXPECT_GT(nanommo::Carries(29.0f), 0.0f);
}

TEST(Loops, FountainFadesWithDistance) {
  Loops loops(1);
  const HeardLoop near = {.name = "fountain", .away = 3.0f};
  const HeardLoop far = {.name = "fountain", .away = 31.0f};
  EXPECT_GT(nanommo::Peak(Listen(loops, {near}, 1.0f).left), 0.1f);
  Listen(loops, {far}, 1.0f);
  EXPECT_LT(nanommo::Peak(Listen(loops, {far}, 1.0f).left), 1e-3f);
}

TEST(Loops, PanToTheSideTheyAreOn) {
  Loops loops(1);
  const Channels heard =
      Listen(loops, {{.name = "fountain", .away = 3.0f, .pan = 0.7f}}, 1.0f);
  EXPECT_LT(nanommo::Peak(heard.left), 0.5f * nanommo::Peak(heard.right));
}

TEST(Loops, UnknownNamesAreSilentUntilTheyHaveSamples) {
  Loops loops(1);
  const HeardLoop violin = {.name = "violin", .away = 3.0f};
  EXPECT_FLOAT_EQ(nanommo::Peak(Listen(loops, {violin}, 0.5f).left), 0.0f);
  loops.Use("violin", Samples(1000, 0.5f));
  EXPECT_GT(nanommo::Peak(Listen(loops, {violin}, 0.5f).left), 0.1f);
}

TEST(Loops, PlayWhatAThreadMakesOnceItIsReady) {
  Loops loops(1);
  std::promise<void> go;
  const std::shared_future<void> gone = go.get_future().share();
  loops.Make("violin", [gone](const std::atomic<bool>&) {
    gone.wait();
    return Samples(1000, 0.5f);
  });
  const HeardLoop violin = {.name = "violin", .away = 3.0f};
  EXPECT_FLOAT_EQ(nanommo::Peak(Listen(loops, {violin}, 0.5f).left), 0.0f);
  go.set_value();
  float peak = 0.0f;
  const auto start = std::chrono::steady_clock::now();
  while (peak == 0.0f &&
         std::chrono::steady_clock::now() - start < std::chrono::seconds(10)) {
    peak = nanommo::Peak(Listen(loops, {violin}, 0.5f).left);
  }
  EXPECT_GT(peak, 0.1f);
}

TEST(Loops, StopWhatAThreadStillMakesAsTheyGo) {
  std::atomic<bool> stopped = false;
  {
    Loops loops(1);
    loops.Make("violin", [&stopped](const std::atomic<bool>& stop) {
      while (!stop) {
        std::this_thread::yield();
      }
      stopped = true;
      return Samples();
    });
  }
  EXPECT_TRUE(stopped);
}

TEST(Loops, FollowThePositionOfTheirSource) {
  Loops loops(1);
  loops.Use("violin", Ramp(4.0f));
  const auto at = [&](double seconds) {
    const Channels heard = Listen(
        loops, {{.name = "violin", .away = 0.0f, .seconds = seconds}}, 1.0f);
    return 4.0f * heard.left.back() / 0.5f;
  };
  EXPECT_NEAR(at(1.0), 2.0f, 0.02f);
  EXPECT_NEAR(at(2.05), 3.0f, 0.02f);
  EXPECT_NEAR(at(4.5), 1.5f, 0.05f);
}
