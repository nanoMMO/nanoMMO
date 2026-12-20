#include "client/scenery/towers.h"

#include <algorithm>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/figures/animator.h"
#include "client/render/cube.h"

namespace {

// How high the cubes reach above the ground under the figure.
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

  // Standing, as tall as its kind's look, with its pointed top in its
  // faction's colour, on a base of the land's rock.
  const std::vector<nanommo::Cube> standing = nanommo::TowerCubes(tower, kRock);
  EXPECT_NEAR(Top(standing, 1.0f), 6.0f, 0.2f);
  EXPECT_EQ(pointed(standing), 1);
  const auto top = std::ranges::find(standing, nanommo::Shape::kSpire,
                                     &nanommo::Cube::shape);
  EXPECT_EQ(top->color.b, 226);
  EXPECT_FLOAT_EQ(top->position.x, 3.0f);
  EXPECT_EQ(standing.front().color.r, kRock.r);

  // Down, a stump, a little over a metre high, with nothing pointed.
  tower.to = nanommo::protocol::MOTION_DEAD;
  const std::vector<nanommo::Cube> stump = nanommo::TowerCubes(tower, kRock);
  EXPECT_LT(Top(stump, 1.0f), 2.0f);
  EXPECT_EQ(pointed(stump), 0);
}
