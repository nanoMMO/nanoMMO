#include "client/scenery/arch.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/render/triangles.h"

TEST(Arch, HasItsWayThroughClearOfStones) {
  const nanommo::Arch arch;
  for (const nanommo::Face& face : nanommo::ArchStones(arch, WHITE, 5)) {
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      const bool inside = std::abs(corner.x) < arch.half - 0.13f &&
                          corner.y > nanommo::kArchSteps + 0.01f &&
                          corner.y < nanommo::kArchSteps + arch.straight;
      EXPECT_FALSE(inside) << corner.x << ", " << corner.y;
    }
  }
}

TEST(Arch, HasARimFromOneFootOverTheTopToTheOther) {
  const nanommo::Arch arch;
  const std::vector<Vector2> rim = nanommo::ArchRim(arch, 8);
  EXPECT_FLOAT_EQ(rim.front().x, -arch.half);
  EXPECT_FLOAT_EQ(rim.back().x, arch.half);
  const auto highest = std::ranges::max_element(rim, {}, &Vector2::y);
  EXPECT_FLOAT_EQ(highest->x, 0.0f);
  EXPECT_FLOAT_EQ(highest->y, arch.top());
  for (std::size_t i = 0; i < rim.size(); ++i) {
    EXPECT_NEAR(rim[i].x, -rim[rim.size() - 1 - i].x, 1e-4f);
    EXPECT_NEAR(rim[i].y, rim[rim.size() - 1 - i].y, 1e-4f);
  }
}

TEST(Arch, HasItsRunesOnTheStonesFromBothFeetUpToTheKeystone) {
  const nanommo::Arch arch;
  const std::vector<nanommo::ArchRune> runes = nanommo::ArchRunes(arch);
  std::vector<int> steps(nanommo::kArchRuneSteps);
  std::vector<float> heights(nanommo::kArchRuneSteps);
  for (const nanommo::ArchRune& rune : runes) {
    ASSERT_GE(rune.step, 0);
    ASSERT_LT(rune.step, nanommo::kArchRuneSteps);
    ++steps[rune.step];
    heights[rune.step] = rune.at.y;
    EXPECT_GT(rune.at.z, arch.deep / 2.0f);
    EXPECT_GE(rune.lean * rune.at.x, 0.0f);
  }
  for (int step = 0; step + 1 < nanommo::kArchRuneSteps; ++step) {
    EXPECT_EQ(steps[step], 2) << step;
    EXPECT_LT(heights[step], heights[step + 1]) << step;
  }
  EXPECT_EQ(steps.back(), 1);
  EXPECT_FLOAT_EQ(runes.back().at.x, 0.0f);
}
