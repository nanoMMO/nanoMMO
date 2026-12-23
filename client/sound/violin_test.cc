#include "client/sound/violin.h"

#include <algorithm>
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
using nanommo::Note;
using nanommo::Samples;

float Likeness(std::span<const float> samples, std::size_t lag) {
  const std::size_t count = samples.size() - lag;
  double both = 0.0;
  double first = 0.0;
  double second = 0.0;
  for (std::size_t i = 0; i < count; ++i) {
    both += samples[i] * samples[i + lag];
    first += samples[i] * samples[i];
    second += samples[i + lag] * samples[i + lag];
  }
  return static_cast<float>(both / std::sqrt(first * second));
}

double Pitch(std::span<const float> samples, double expected) {
  constexpr int kPeriods = 20;
  const double around = kPeriods * kRate / expected;
  std::size_t best = 0;
  float most = -1.0f;
  for (auto lag = static_cast<std::size_t>(0.98 * around); lag < 1.02 * around;
       ++lag) {
    if (const float likeness = Likeness(samples, lag); likeness > most) {
      most = likeness;
      best = lag;
    }
  }
  return kPeriods * static_cast<double>(kRate) / static_cast<double>(best);
}

double Cents(double hertz, double expected) {
  return 1200.0 * std::log2(hertz / expected);
}

}  // namespace

TEST(Violin, LoopsTheWaltzInTuneWithoutASeam) {
  const std::span<const Note> tune = nanommo::Waltz();
  const std::atomic<bool> stop = false;
  const Samples loop = nanommo::ViolinSound(tune, stop);

  const double seconds = 32 * 3 * 60.0 / 66 + 0.62 + 0.8;
  EXPECT_NEAR(nanommo::SecondsOf(tune), seconds, 1e-9);
  ASSERT_EQ(loop.size(), static_cast<std::size_t>(seconds * kRate));
  EXPECT_FLOAT_EQ(nanommo::Peak(loop), 0.8f);

  float steepest = 0.0f;
  for (std::size_t i = 1; i <= 500; ++i) {
    steepest =
        std::max({steepest, std::abs(loop[i] - loop[i - 1]),
                  std::abs(loop[loop.size() - i] - loop[loop.size() - i - 1])});
  }
  EXPECT_LT(std::abs(loop.front() - loop.back()), 1.2f * steepest);

  constexpr double kVibrato = 35.0;
  int measured = 0;
  double at = 0.0;
  for (const Note& note : tune) {
    if (note.midi != 0 && note.beats >= 1.5) {
      const auto middle = static_cast<std::size_t>(
          (at + 0.5 * nanommo::SecondsOf(note)) * kRate);
      const double hertz = nanommo::Hertz(note.midi);
      EXPECT_NEAR(
          Cents(Pitch(std::span(loop).subspan(middle, kRate / 6), hertz),
                hertz),
          0.0, kVibrato)
          << "MIDI note " << note.midi << " at " << at << " s";
      ++measured;
    }
    at += nanommo::SecondsOf(note);
  }
  EXPECT_GT(measured, 20);
}

TEST(Violin, StopsEarly) {
  const std::atomic<bool> stop = true;
  EXPECT_TRUE(nanommo::ViolinSound(nanommo::Waltz(), stop).empty());
}
