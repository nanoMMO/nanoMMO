#include "tools/bot/outing.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <map>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "tools/bot/crowd.h"

namespace nanommo {
namespace {

class OutingTest : public testing::Test {
 protected:
  static Terrain TerrainOf(const char* name) {
    const auto world = ReadWorld(NANOMMO_CONTENT);
    const int land = LandNamed(name);
    return Terrain(1 + Lands()[land].seed, ShapeOf(*world, land));
  }

  static Sights In(const char* name, const Terrain& terrain) {
    const auto world = ReadWorld(NANOMMO_CONTENT);
    return SightsOf(LandOf(*world, LandNamed(name)), terrain);
  }
};

TEST_F(OutingTest, KnowsTheShopsTheMusicAndTheStreetsOfTheMeadows) {
  const Terrain terrain = TerrainOf("Meadows");
  const Sights sights = In("Meadows", terrain);
  EXPECT_GE(sights.shops.size(), 6u);
  EXPECT_GE(sights.shows.size(), 5u);
  EXPECT_GE(sights.streets.size(), 4u);
  EXPECT_EQ(sights.grounds.size(), 2u);
}

TEST_F(OutingTest, SendsTheBotsAllOverTheMeadows) {
  const Terrain terrain = TerrainOf("Meadows");
  const WorldGround ground(terrain);
  const Sights sights = In("Meadows", terrain);
  std::map<Outing::Kind, int> kinds;
  int empty = 0;
  for (uint32_t number = 2; number < 102; ++number) {
    for (uint32_t turn = 0; turn < 20; ++turn) {
      const Outing outing = PlanOuting(sights, terrain, number, turn);
      ++kinds[outing.kind];
      empty += outing.stops.empty() ? 1 : 0;
      for (const Outing::Stop& stop : outing.stops) {
        EXPECT_TRUE(CanStand(&ground, stop.at));
        EXPECT_TRUE(outing.kind != Outing::Kind::kHunt ||
                    !terrain.InTown(stop.at.x, stop.at.z));
        EXPECT_TRUE(outing.kind == Outing::Kind::kHunt ||
                    std::hypot(stop.at.x, stop.at.z) < 43.0f);
      }
    }
  }
  std::cout << empty << " of 2000 outings have nowhere to go\n";
  EXPECT_LT(empty, 100);
  EXPECT_GT(kinds[Outing::Kind::kHunt], 500);
  EXPECT_GT(kinds[Outing::Kind::kShow], 200);
  EXPECT_GT(kinds[Outing::Kind::kShop], 200);
  EXPECT_GT(kinds[Outing::Kind::kWalk], 200);
}

TEST_F(OutingTest, KeepsAGroupTogether) {
  const Terrain terrain = TerrainOf("Meadows");
  const Sights sights = In("Meadows", terrain);
  for (uint32_t number = 3; number < 102; ++number) {
    if (CrowdSpotOf(number).group != CrowdSpotOf(number - 1).group) {
      continue;
    }
    for (uint32_t turn = 0; turn < 20; ++turn) {
      const Outing one = PlanOuting(sights, terrain, number - 1, turn);
      const Outing two = PlanOuting(sights, terrain, number, turn);
      ASSERT_EQ(one.kind, two.kind);
      if (one.kind == Outing::Kind::kShow && !one.stops.empty() &&
          !two.stops.empty()) {
        const float away = std::hypot(one.stops[0].at.x - two.stops[0].at.x,
                                      one.stops[0].at.z - two.stops[0].at.z);
        EXPECT_GT(away, 0.7f);
        EXPECT_LT(away, 2.0f);
      }
    }
  }
}

TEST_F(OutingTest, SpendsTurnsInTheLandsNextToItsOwn) {
  ASSERT_TRUE(ReadWorld(NANOMMO_CONTENT).ok());
  const int meadows = LandNamed("Meadows");
  EXPECT_EQ(LandOfTurn(meadows, 2, 1), meadows);

  JoinLands(true);
  std::map<int, int> turns;
  for (uint32_t number = 2; number < 102; ++number) {
    for (uint32_t turn = 0; turn < 30; ++turn) {
      const int land = LandOfTurn(meadows, number, turn);
      ++turns[land];
      if (CrowdSpotOf(number).group == CrowdSpotOf(number + 1).group) {
        EXPECT_EQ(LandOfTurn(meadows, number + 1, turn), land);
      }
    }
  }
  const int crypt = LandNamed("Crypt");
  EXPECT_EQ(LandOfTurn(crypt, 2, 1), crypt);
  JoinLands(false);

  EXPECT_EQ(turns.size(), 3u);
  for (const char* name : {"Meadows", "Candlemere", "Ashlands"}) {
    EXPECT_NEAR(turns[LandNamed(name)], 1000, 200) << name;
  }
}

TEST_F(OutingTest, HuntsAroundTheTownOfALandWithoutALake) {
  const Terrain terrain = TerrainOf("Ashlands");
  const Sights sights = In("Ashlands", terrain);
  int stops = 0;
  for (uint32_t number = 2; number < 50; ++number) {
    stops +=
        static_cast<int>(PlanOuting(sights, terrain, number, 1).stops.size());
  }
  EXPECT_GT(stops, 50);
}

TEST_F(OutingTest, PicksPreyThatIsCloseAliveAndNotTooStrong) {
  std::map<uint32_t, protocol::Monster> monsters;
  const auto add = [&](uint32_t id, float x, uint32_t level) {
    protocol::Monster& monster = monsters[id];
    monster.set_id(id);
    monster.set_drawn_x(x);
    monster.set_level(level);
  };
  add(1, 2.0f, 30);
  add(2, 6.0f, 5);
  add(3, 3.0f, 5);
  add(4, 40.0f, 1);
  add(5, 1.0f, 5);
  monsters[5].set_motion(protocol::MOTION_DEAD);
  add(6, 1.5f, 5);
  monsters[6].set_phase(1);
  add(7, 1.0f, 5);
  monsters[7].set_kind(9);
  MonsterTable table;
  table.kinds[9].set_peaceful(true);
  EXPECT_EQ(Prey(table, monsters, {}, 16.0f, 4, 0), 3u);
  EXPECT_EQ(Prey(table, monsters, {}, 16.0f, 4, 1), 2u);
  EXPECT_EQ(Prey(table, monsters, {}, 16.0f, 1, 0), 0u);
}

}  // namespace
}  // namespace nanommo
