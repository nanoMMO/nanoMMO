#include "client/scenery/standards.h"

#include <algorithm>
#include <vector>

#include "gtest/gtest.h"

#include "client/render/cube.h"
#include "common/content/content.h"
#include "common/terrain/terrain.h"

TEST(Standards, AreInTheColoursOfWhoeverHoldsThem) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::protocol::Battle battle;
  battle.set_left(600);

  // As Campus Martius opens, its wardens hold all four, which are grey.
  std::vector<nanommo::Banner> banners =
      nanommo::Banners(content.campus, battle, content.factions);
  ASSERT_EQ(banners.size(), 4u);
  EXPECT_EQ(banners[0].point, 1u);
  EXPECT_FLOAT_EQ(banners[1].x, 24.2f);
  EXPECT_EQ(banners[0].holder, 0u);
  EXPECT_EQ(banners[0].color.r, banners[3].color.r);

  // Fortuna's taken the Eagle, which is in its gold.
  (*battle.mutable_points())[1] = 2;
  banners = nanommo::Banners(content.campus, battle, content.factions);
  EXPECT_EQ(banners[0].holder, 2u);
  const Color gold = GetColor(content.factions.at(2).color());
  EXPECT_EQ(banners[0].color.r, gold.r);
  EXPECT_EQ(banners[0].color.b, gold.b);
  EXPECT_NE(banners[1].color.b, gold.b);
}

TEST(Standards, AreARingOfStonesRoundAPoleWithItsCloth) {
  const nanommo::Terrain board;
  const std::vector<nanommo::Banner> banners = {
      {.point = 1, .x = 0.0f, .z = 0.0f, .color = {10, 20, 30, 255}},
      {.point = 2, .x = 20.0f, .z = 0.0f, .color = {40, 50, 60, 255}}};
  const std::vector<nanommo::Cube> cubes =
      nanommo::StandardCubes(board, banners);
  EXPECT_EQ(
      std::ranges::count(cubes, nanommo::Shape::kSpire, &nanommo::Cube::shape),
      16);

  // The cloth's the one cube in the banner's colour, and hangs high, from
  // the bar across the pole's top, over a boss's head.
  const auto cloth = std::ranges::find_if(cubes, [](const nanommo::Cube& cube) {
    return cube.color.r == 40 && cube.color.b == 60;
  });
  ASSERT_NE(cloth, cubes.end());
  EXPECT_FLOAT_EQ(cloth->position.x, 20.0f);
  EXPECT_GT(cloth->position.y - cloth->size.y / 2, 4.0f);
  EXPECT_EQ(
      std::ranges::count_if(
          cubes, [](const nanommo::Cube& cube) { return cube.color.r == 10; }),
      1);
}
