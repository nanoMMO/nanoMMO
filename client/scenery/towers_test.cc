#include "client/scenery/towers.h"

#include <algorithm>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/render/cube.h"

namespace {
float Top(const std::vector<nanommo::Cube>& cubes, float ground) {
  float top = ground;
  for (const nanommo::Cube& cube : cubes) {
    top = std::max(top, cube.position.y + cube.size.y / 2);
  }
  return top - ground;
}

}  // namespace

TEST(Towers, AreStonesInTheirFactionsColoursAndAStumpOnceDown) {
  constexpr Color kRock{128, 120, 112, 255};
  nanommo::Figure tower{.monster = true,
                        .color = {74, 144, 226, 255},
                        .tower = true,
                        .position = {3.0f, 1.0f, 4.0f}};
  const auto pointed = [](const std::vector<nanommo::Cube>& cubes) {
    return std::ranges::count(cubes, nanommo::Shape::kSpire,
                              &nanommo::Cube::shape);
  };

  const std::vector<nanommo::Cube> standing = nanommo::TowerCubes(tower, kRock);
  EXPECT_NEAR(Top(standing, 1.0f), 7.3f, 0.2f);
  EXPECT_EQ(pointed(standing), 4);
  float around = 0.0f;
  for (const nanommo::Cube& cube : standing) {
    if (cube.shape == nanommo::Shape::kSpire) {
      EXPECT_EQ(cube.color.b, 226);
      around += cube.position.x - 3.0f;
    }
  }
  EXPECT_NEAR(around, 0.0f, 0.001f);

  tower.to = nanommo::protocol::MOTION_DEAD;
  const std::vector<nanommo::Cube> stump = nanommo::TowerCubes(tower, kRock);
  EXPECT_LT(Top(stump, 1.0f), 2.0f);
  EXPECT_EQ(pointed(stump), 0);
}
