#include "client/sound/pyrotechnics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "gtest/gtest.h"

#include "client/sound/synth.h"

namespace {

using nanommo::Samples;

float LoudFrom(const Samples& samples, float from, float to) {
  double sum = 0.0;
  const int first = nanommo::SamplesIn(from);
  const int last =
      std::min(nanommo::SamplesIn(to), static_cast<int>(samples.size()));
  for (int i = first; i < last; ++i) {
    sum += samples[i] * samples[i];
  }
  return last > first ? std::sqrt(static_cast<float>(sum) / (last - first))
                      : 0.0f;
}

}  // namespace

TEST(Pyrotechnics, BurstHitsAtOnceAndRollsOn) {
  const Samples burst = nanommo::ShellBurst(3);
  ASSERT_TRUE(std::ranges::all_of(
      burst, [](float sample) { return std::isfinite(sample); }));
  EXPECT_LE(nanommo::Peak(burst), 1.0f);
  EXPECT_GT(LoudFrom(burst, 0.0f, 0.15f), 3.0f * LoudFrom(burst, 1.0f, 1.5f));
  EXPECT_GT(LoudFrom(burst, 1.0f, 1.5f), 0.004f);
  EXPECT_GT(burst.size(), static_cast<std::size_t>(nanommo::SamplesIn(2.5f)));
}

TEST(Pyrotechnics, DifferFromTakeToTake) {
  for (const auto& make :
       {nanommo::Liftoff, nanommo::ShellBurst, nanommo::Sparkles}) {
    EXPECT_EQ(make(1), make(1));
    EXPECT_NE(make(1), make(2));
    EXPECT_GT(nanommo::Peak(make(1)), 0.5f);
  }
}
