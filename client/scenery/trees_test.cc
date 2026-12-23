#include "client/scenery/trees.h"

#include <algorithm>
#include <vector>

#include <gtest/gtest.h>

namespace {
TEST(Trees, GrowTheSameTreeFromTheSameSeed) {
  const std::vector<nanommo::Face> one = nanommo::GrowTree(7).faces;
  const std::vector<nanommo::Face> again = nanommo::GrowTree(7).faces;
  const std::vector<nanommo::Face> other = nanommo::GrowTree(8).faces;
  ASSERT_EQ(one.size(), again.size());
  ASSERT_FALSE(one.empty());
  EXPECT_FLOAT_EQ(one.back().c.x, again.back().c.x);
  EXPECT_FLOAT_EQ(one.back().c.y, again.back().c.y);
  EXPECT_NE(one.back().c.x, other.back().c.x);
}

TEST(Trees, StandInTheGroundAMetreTallOrMoreWhateverTheirSize) {
  for (uint32_t seed = 0; seed < 50; ++seed) {
    const float metres = seed % 2 == 0 ? nanommo::kTreeHeight : 30.0f;
    float lowest = 1.0f;
    float tallest = 0.0f;
    for (const nanommo::Face& face : nanommo::GrowTree(seed, metres).faces) {
      lowest = std::min({lowest, face.a.y, face.b.y, face.c.y});
      tallest = std::max({tallest, face.a.y, face.b.y, face.c.y});
    }
    EXPECT_LT(lowest * metres, -0.2f) << seed;
    EXPECT_GE(tallest, 1.0f) << seed;
  }
}

}  // namespace
