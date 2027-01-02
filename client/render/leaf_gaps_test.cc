#include "client/render/leaf_gaps.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

#include <gtest/gtest.h>

namespace {

constexpr int kSide = nanommo::LeafGaps::kSide;

TEST(LeafGaps, TakeAroundASixthOfACrownAndNineTenthsOfItsRim) {
  const std::vector<unsigned char> texels = nanommo::LeafGaps::Drawn();
  const auto open = [&](float limit) {
    return static_cast<float>(std::ranges::count_if(
               texels,
               [&](unsigned char texel) { return texel > 255.0f * limit; })) /
           static_cast<float>(texels.size());
  };

  EXPECT_NEAR(open(0.66f), 0.16f, 0.03f);
  EXPECT_NEAR(open(0.3f), 0.9f, 0.03f);
}

TEST(LeafGaps, RepeatWithoutASeam) {
  const std::vector<unsigned char> texels = nanommo::LeafGaps::Drawn();
  const auto at = [&](int column, int row) -> int {
    return texels[(row % kSide) * kSide + column % kSide];
  };
  const auto step = [&](int column) {
    int most = 0;
    for (int k = 0; k < kSide; ++k) {
      most = std::max({most, std::abs(at(column, k) - at(column + 1, k)),
                       std::abs(at(k, column) - at(k, column + 1))});
    }
    return most;
  };
  int inside = 0;
  for (int column = 0; column < kSide - 1; ++column) {
    inside = std::max(inside, step(column));
  }

  EXPECT_LE(step(kSide - 1), inside);
}

}  // namespace
