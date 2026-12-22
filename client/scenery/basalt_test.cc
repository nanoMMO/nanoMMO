#include "client/scenery/basalt.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/render/triangles.h"

TEST(Basalt, StandsWithinItsStacksAndGetsLowerOnTheWayOut) {
  const nanommo::Stack stack{.x = 10.0f,
                             .z = -5.0f,
                             .radius = 6.0f,
                             .height = 9.0f,
                             .falls = 1.0f,
                             .rough = 0.2f};
  float middle = -10.0f;
  float edge = -10.0f;
  for (const nanommo::Face& face :
       nanommo::BasaltColumns({stack}, GRAY, WHITE, 3)) {
    const float out = std::hypot(face.a.x - stack.x, face.a.z - stack.z);
    EXPECT_LT(out, 1.4f * stack.radius + 1.0f);
    float& top = out < 1.5f ? middle : edge;
    if (out < 1.5f || out > 5.0f) {
      top = std::max(top, face.a.y);
    }
  }
  EXPECT_NEAR(middle, stack.height, 1.0f);
  EXPECT_LT(edge, 0.7f * middle);
}

TEST(Basalt, IsTheSameFromTheSameSeed) {
  const std::vector<nanommo::Stack> stacks = {{.radius = 3.0f}};
  const auto one = nanommo::BasaltColumns(stacks, GRAY, WHITE, 3);
  const auto two = nanommo::BasaltColumns(stacks, GRAY, WHITE, 3);
  ASSERT_EQ(one.size(), two.size());
  for (std::size_t i = 0; i < one.size(); ++i) {
    EXPECT_FLOAT_EQ(one[i].a.y, two[i].a.y);
  }
}

TEST(Volcano, ItsLavaRunsDownOnTopOfTheSlopes) {
  const nanommo::Volcano volcano;
  const std::vector<nanommo::RunCorner> corners = nanommo::LavaRuns(volcano, 9);
  ASSERT_FALSE(corners.empty());
  ASSERT_EQ(corners.size() % 3, 0u);
  for (const nanommo::RunCorner& corner : corners) {
    const float ground = volcano.Height(std::atan2(corner.at.z, corner.at.x),
                                        std::hypot(corner.at.x, corner.at.z));
    EXPECT_GT(corner.at.y, ground);
    EXPECT_GE(corner.heat, 0.0f);
    EXPECT_LE(corner.heat, 1.0f);
  }
}
