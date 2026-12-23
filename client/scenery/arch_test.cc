#include "client/scenery/arch.h"

#include <cmath>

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
