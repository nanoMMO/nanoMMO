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
