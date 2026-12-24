#include "client/scenery/gate.h"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <vector>

#include "gtest/gtest.h"

#include "client/render/cube.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

TEST(Gate, HasPillarsWithCrystalsOutsideACrossing) {
  const nanommo::Terrain board;
  for (const nanommo::Gate& gate : nanommo::Gates()) {
    const std::vector<nanommo::Cube> cubes =
        nanommo::GateCubes(board, gate.land);
    const std::ptrdiff_t alone = std::ranges::count_if(
        nanommo::Gates(), [&](const nanommo::Gate& other) {
          return other.land == gate.land && !other.facing;
        });
    EXPECT_EQ(std::ranges::count(cubes, nanommo::Shape::kCrystal,
                                 &nanommo::Cube::shape),
              4 * alone);
  }
}

TEST(Gate, IsARoundPlatformOnTwoCobbledSteps) {
  const nanommo::Terrain board;
  const std::vector<nanommo::Cube> cubes = nanommo::GateCubes(board, 0);
  const auto count = [&cubes](nanommo::Shape shape) {
    return std::ranges::count(cubes, shape, &nanommo::Cube::shape);
  };
  const std::ptrdiff_t gates =
      std::ranges::count(nanommo::Gates(), 0, &nanommo::Gate::land);
  ASSERT_GE(gates, 2);
  EXPECT_EQ(count(nanommo::Shape::kDisc), 2 * gates);
  EXPECT_GT(count(nanommo::Shape::kBox), 2 * (2 + 100));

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
