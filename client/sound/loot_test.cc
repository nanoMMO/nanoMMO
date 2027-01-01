#include "client/sound/loot.h"

#include <cstdint>

#include "gtest/gtest.h"

#include "client/sound/synth.h"

namespace nanommo {
namespace {

TEST(PickUp, IsShortAndInTheSameRangeOfLoudnessForEachTake) {
  for (uint32_t seed = 1; seed <= 8; ++seed) {
    const Samples taken = PickUp(seed);
    EXPECT_LT(taken.size(), SamplesIn(0.6f));
    EXPECT_LE(Peak(taken), 0.71f);
    EXPECT_GT(Loudness(taken), -28.0f);
    EXPECT_LT(Loudness(taken), -18.0f);
  }
}

}  // namespace
}  // namespace nanommo
