#include "tools/bot/wander.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

TEST(Wander, HoldsDirectionsLikeTheKeysWould) {
  std::mt19937 random(1);
  std::set<std::pair<float, float>> seen;
  for (int i = 0; i < 1000; ++i) {
    const nanommo::protocol::Input input = nanommo::RandomDirection(random);
    seen.insert({input.x(), input.z()});
  }

  EXPECT_EQ(seen.size(), 9u);
  for (const auto& [x, z] : seen) {
    EXPECT_TRUE(x == -1.0f || x == 0.0f || x == 1.0f);
    EXPECT_TRUE(z == -1.0f || z == 0.0f || z == 1.0f);
  }
}

TEST(Wander, RunsAboutAThirdOfTheTime) {
  std::mt19937 random(1);
  int runs = 0;
  for (int i = 0; i < 1000; ++i) {
    runs += nanommo::RandomDirection(random).run() ? 1 : 0;
  }

  EXPECT_GT(runs, 280);
  EXPECT_LT(runs, 390);
}

TEST(Wander, HoldsForHalfASecondToThreeSeconds) {
  std::mt19937 random(1);
  for (int i = 0; i < 1000; ++i) {
    const auto hold = nanommo::RandomHold(random);
    EXPECT_GE(hold, std::chrono::milliseconds(500));
    EXPECT_LE(hold, std::chrono::milliseconds(3000));
  }
}

TEST(Wander, StopsBeforeDeepWaterAndLavaAndLeavesThem) {
  const auto content = nanommo::ReadWorld(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok());
  const auto kept = [&](const char* name, float x, float z, float to_x,
                        float to_z) {
    const int land = nanommo::LandNamed(name);
    const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                   nanommo::ShapeOf(*content, land));
    nanommo::protocol::Input keys;
    keys.set_x(to_x);
    keys.set_z(to_z);
    nanommo::StayAshore(terrain, {.x = x, .z = z}, keys);
    return keys.x() != 0.0f || keys.z() != 0.0f;
  };
  EXPECT_FALSE(kept("Meadows", -44.0f, 20.0f, -1.0f, 0.0f));
  EXPECT_TRUE(kept("Meadows", -44.0f, 20.0f, 1.0f, 0.0f));
  EXPECT_TRUE(kept("Meadows", -53.0f, 20.0f, -1.0f, 0.0f));
  EXPECT_FALSE(kept("Ashlands", 6.0f, 149.8f, 0.0f, 1.0f));
  EXPECT_TRUE(kept("Ashlands", 6.0f, 149.8f, 0.0f, -1.0f));
  EXPECT_TRUE(kept("Ashlands", 6.0f, 160.0f, 0.0f, -1.0f));
}

TEST(Wander, JumpsOverLowThingsAheadAndLeavesWallsAlone) {
  const auto content = nanommo::ReadWorld(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok());
  const nanommo::Terrain terrain(1 + nanommo::Lands()[0].seed,
                                 nanommo::ShapeOf(*content, 0));
  int helped = 0;
  int blocked = 0;
  for (float x = -60.0f; x <= 60.0f; x += 0.7f) {
    for (float z = -60.0f; z <= 60.0f; z += 0.7f) {
      const nanommo::Position at{.x = x, .z = z};
      if (!terrain.Walkable(at) || terrain.Swims(at)) {
        continue;
      }
      nanommo::protocol::Input keys;
      EXPECT_FALSE(nanommo::JumpHelps(terrain, at, keys));
      keys.set_x(1.0f);
      keys.set_run(true);
      const bool open = terrain.Walkable({.x = x + 0.7f, .z = z});
      const bool helps = nanommo::JumpHelps(terrain, at, keys);
      EXPECT_FALSE(helps && open && !terrain.Swims({.x = x + 0.7f, .z = z}));
      helped += helps ? 1 : 0;
      blocked += open || helps ? 0 : 1;
    }
  }
  EXPECT_GT(helped, 20);
  EXPECT_GT(blocked, 20);
}

TEST(Wander, TravelsUntilItArrivesOrStopsGettingCloser) {
  nanommo::Trip trip{.to_x = 10.0f};
  const std::optional<nanommo::protocol::Input> input =
      nanommo::Travel(trip, 0.0f, 0.0f);
  ASSERT_TRUE(input.has_value());
  EXPECT_FLOAT_EQ(input->x(), 1.0f);
  EXPECT_FLOAT_EQ(input->z(), 0.0f);
  EXPECT_TRUE(input->run());
  EXPECT_FALSE(nanommo::Travel(trip, 8.0f, 0.0f).has_value());

  nanommo::Trip blocked{.to_x = 10.0f};
  for (int i = 0; i < 3; ++i) {
    EXPECT_TRUE(nanommo::Travel(blocked, 4.0f, 0.0f).has_value());
  }
  EXPECT_FALSE(nanommo::Travel(blocked, 4.0f, 0.0f).has_value());
}

TEST(Wander, StrollsInsideTheTown) {
  std::mt19937 random(5);
  float farthest = 0.0f;
  for (int i = 0; i < 1000; ++i) {
    const nanommo::Trip trip = nanommo::TownTrip(random);
    farthest = std::max(farthest, std::hypot(trip.to_x, trip.to_z));
  }
  EXPECT_LE(farthest, nanommo::kTownStroll);
  EXPECT_GT(farthest, nanommo::kTownStroll * 0.9f);
}

TEST(Wander, GoesThroughTheGateOnATripInFive) {
  std::mt19937 random(1);
  const nanommo::Gate gate{.place = {.x = 0.0f, .z = -10.0f}, .to = 2};
  int through = 0;
  for (int i = 0; i < 1000; ++i) {
    const nanommo::Trip trip = nanommo::RandomTrip(random, &gate);
    if (trip.through) {
      ++through;
      EXPECT_EQ(trip.through, 2u);
      EXPECT_EQ(trip.to_x, gate.place.x);
      EXPECT_EQ(trip.to_z, gate.place.z);
      EXPECT_LT(trip.there, nanommo::kPassageReach);
    }
    EXPECT_FALSE(nanommo::RandomTrip(random, nullptr).through.has_value());
  }

  EXPECT_GT(through, 150);
  EXPECT_LT(through, 250);
}

TEST(Wander, StepsOutOfAMonstersSkillOnItsWay) {
  const nanommo::MonsterTable table = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 2
      skills {
        id: 1
        name: "Ground Slam"
        size: 3
        range: 1.5
        telegraph_ms: 2000
        cooldown_ms: 10000
      }
    }
  )pb");
  std::map<uint32_t, nanommo::protocol::Monster> monsters;
  nanommo::protocol::Monster* skeleton = &monsters[1];
  skeleton->set_kind(2);
  skeleton->set_drawn_x(10.0f);
  skeleton->set_motion(nanommo::protocol::MOTION_SKILL);
  skeleton->set_skill(1);

  const std::optional<nanommo::protocol::Input> out =
      nanommo::StepOut(table, monsters, 9.0f, 0.0f);
  ASSERT_TRUE(out.has_value());
  EXPECT_FLOAT_EQ(out->x(), -1.0f);
  EXPECT_FLOAT_EQ(out->z(), 0.0f);
  EXPECT_TRUE(out->run());
  EXPECT_FALSE(out->attack());
  EXPECT_TRUE(nanommo::StepOut(table, monsters, 6.5f, 0.0f).has_value());
  EXPECT_FALSE(nanommo::StepOut(table, monsters, 5.5f, 0.0f).has_value());

  skeleton->set_motion(nanommo::protocol::MOTION_ATTACK);
  EXPECT_FALSE(nanommo::StepOut(table, monsters, 9.0f, 0.0f).has_value());
}

TEST(Wander, StepsOutOfTheNearerSideOfANarrowCone) {
  const nanommo::MonsterTable table = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 4
      skills {
        id: 1
        name: "Bone Lance"
        shape: CONE
        size: 14
        arc: 30
        range: 14
        telegraph_ms: 2200
        cooldown_ms: 12000
      }
      skills {
        id: 2
        name: "Grave Sweep"
        shape: CONE
        size: 7
        arc: 120
        range: 4
        telegraph_ms: 1800
        cooldown_ms: 7000
      }
    }
  )pb");
  std::map<uint32_t, nanommo::protocol::Monster> monsters;
  nanommo::protocol::Monster* colossus = &monsters[1];
  colossus->set_kind(4);
  colossus->set_motion(nanommo::protocol::MOTION_SKILL);
  colossus->set_skill(1);

  std::optional<nanommo::protocol::Input> out =
      nanommo::StepOut(table, monsters, 0.2f, 2.0f);
  ASSERT_TRUE(out.has_value());
  EXPECT_FLOAT_EQ(out->x(), 1.0f);
  EXPECT_NEAR(out->z(), 0.0f, 1e-6f);

  colossus->set_skill(2);
  out = nanommo::StepOut(table, monsters, 0.2f, 6.5f);
  ASSERT_TRUE(out.has_value());
  EXPECT_GT(out->z(), 0.99f);
}

TEST(Wander, StepsOutOfCorruptedGround) {
  std::vector<nanommo::protocol::Blight> blights(1);
  blights[0].set_x_cm(1000);
  blights[0].set_radius_cm(400);
  const std::optional<nanommo::protocol::Input> out =
      nanommo::StepOut(blights, 7.0f, 0.0f);
  ASSERT_TRUE(out.has_value());
  EXPECT_FLOAT_EQ(out->x(), -1.0f);
  EXPECT_FLOAT_EQ(out->z(), 0.0f);
  EXPECT_FALSE(nanommo::StepOut(blights, 5.5f, 0.0f).has_value());
}
