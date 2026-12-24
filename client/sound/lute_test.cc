#include "client/sound/lute.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <span>

#include "gtest/gtest.h"

#include "client/sound/bowing.h"
#include "client/sound/synth.h"
#include "client/sound/tune.h"

namespace {

using nanommo::kRate;
using nanommo::LuteBar;
using nanommo::Samples;

const std::atomic<bool> kGoes = false;

double Likeness(std::span<const float> samples, std::size_t lag) {
  double both = 0.0;
  double first = 0.0;
  double second = 0.0;
  for (std::size_t i = 0; i + lag < samples.size(); ++i) {
    both += samples[i] * samples[i + lag];
    first += samples[i] * samples[i];
    second += samples[i + lag] * samples[i + lag];
  }
  return both / std::sqrt(first * second);
}

double Pitch(std::span<const float> samples, double expected) {
  constexpr int kPeriods = 20;
  const double around = kPeriods * kRate / expected;
  std::size_t best = 0;
  double most = -1.0;
  for (auto lag = static_cast<std::size_t>(0.98 * around); lag < 1.02 * around;
       ++lag) {
    if (const double likeness = Likeness(samples, lag); likeness > most) {
      most = likeness;
      best = lag;
    }
  }
  return kPeriods * static_cast<double>(kRate) / static_cast<double>(best);
}

}  // namespace

TEST(Lute, LoopsTheLullabyWithoutASeam) {
  const Samples loop = nanommo::LuteSound(nanommo::Lullaby(), kGoes);
  ASSERT_EQ(loop.size(), static_cast<std::size_t>(24 * 6 * 0.32 * kRate));
  EXPECT_FLOAT_EQ(nanommo::Peak(loop), 0.8f);
  EXPECT_GT(nanommo::Loudness(loop), -18.0f);

  float steepest = 0.0f;
  for (std::size_t i = 1; i <= 500; ++i) {
    steepest =
        std::max({steepest, std::abs(loop[i] - loop[i - 1]),
                  std::abs(loop[loop.size() - i] - loop[loop.size() - i - 1])});
  }
  EXPECT_LT(std::abs(loop.front() - loop.back()), 1.2f * steepest);
}

TEST(Lute, PlucksInTune) {
  for (const int midi : {43, 50, 57, 62, 69, 76}) {
    std::array<LuteBar, 2> bars{};
    bars[0].top[0] = midi;
    const Samples loop = nanommo::LuteSound(bars, kGoes);
    const double hertz = nanommo::Hertz(midi);
    const double plucked =
        Pitch(std::span(loop).subspan(kRate / 3, kRate / 2), hertz);
    EXPECT_NEAR(1200.0 * std::log2(plucked / hertz), 0.0, 6.0)
        << "MIDI note " << midi;
  }
}

TEST(Lute, NotesFadeAway) {
  std::array<LuteBar, 3> bars{};
  bars[0].low[0] = 50;
  const Samples loop = nanommo::LuteSound(bars, kGoes);
  const auto second = [&](std::size_t at) {
    const auto from = loop.begin() + at * kRate;
    return nanommo::Loudness(Samples(from, from + kRate));
  };
  EXPECT_GT(second(0), second(1) + 5.0f);
  EXPECT_GT(second(1), second(3) + 15.0f);
}

TEST(Lute, StopsEarly) {
  const std::atomic<bool> stop = true;
  EXPECT_TRUE(nanommo::LuteSound(nanommo::Lullaby(), stop).empty());
}
