#include "client/scenery/gate.h"

#include <algorithm>
#include <iterator>
#include <vector>

#include "gtest/gtest.h"

#include "client/render/cube.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

TEST(Gate, IsARoundPlatformOnTwoCobbledStepsWithCrystalPillars) {
  const nanommo::Terrain board;
  // The Meadows have two gates.
  const std::vector<nanommo::Cube> cubes = nanommo::GateCubes(board, 0);
  const auto count = [&cubes](nanommo::Shape shape) {
    return std::ranges::count(cubes, shape, &nanommo::Cube::shape);
  };
  EXPECT_EQ(count(nanommo::Shape::kCrystal), 8);
  EXPECT_EQ(count(nanommo::Shape::kDisc), 4);
  // Two steps of cobbles, and four pillars of three blocks each, a gate,
  // with a crystal on each.
  EXPECT_GT(count(nanommo::Shape::kBox), 2 * (2 + 4 * 3 + 100));

  // The sky's colour sits inside the rim, and stands a little above it.
  std::vector<nanommo::Cube> discs;
  std::ranges::copy_if(cubes, std::back_inserter(discs),
                       [](const nanommo::Cube& cube) {
                         return cube.shape == nanommo::Shape::kDisc;
                       });
  const nanommo::Cube& rim = discs[0];
  const nanommo::Cube& inside = discs[1];
  EXPECT_LT(inside.size.x, rim.size.x);
  EXPECT_GT(inside.position.y + inside.size.y / 2,
            rim.position.y + rim.size.y / 2);
  EXPECT_FLOAT_EQ(inside.size.x, 2 * nanommo::kGateRadius);
}
