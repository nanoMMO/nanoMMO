#include "client/scenery/standards.h"

#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"

TEST(Standards, AreInTheColoursOfWhoeverHoldsThem) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::protocol::Battle battle;
  battle.set_left(600);

  std::vector<nanommo::Banner> banners =
      nanommo::Banners(content.campus, battle, content.factions);
  ASSERT_EQ(banners.size(), 4u);
  EXPECT_EQ(banners[0].point, 1u);
  EXPECT_FLOAT_EQ(banners[1].x, 67.3f);
  EXPECT_EQ(banners[0].holder, 0u);
  EXPECT_EQ(banners[0].color.r, banners[3].color.r);

  (*battle.mutable_points())[1] = 2;
  banners = nanommo::Banners(content.campus, battle, content.factions);
  EXPECT_EQ(banners[0].holder, 2u);
  const Color gold = GetColor(content.factions.at(2).color());
  EXPECT_EQ(banners[0].color.r, gold.r);
  EXPECT_EQ(banners[0].color.b, gold.b);
  EXPECT_NE(banners[1].color.b, gold.b);
  EXPECT_EQ(banners[0].emblem, content.factions.at(2).emblem());
  EXPECT_EQ(banners[1].emblem, nanommo::factions::EMBLEM_NONE);
}
