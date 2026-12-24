#include "tools/bot/campus.h"

#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <random>
#include <set>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/terrain/lands.h"
#include "tools/bot/factions.h"

namespace {
using nanommo::Errand;

constexpr uint32_t kConcordia = 1;
constexpr uint32_t kVictoria = 3;
constexpr uint32_t kVictoriasHerald = 9;
constexpr int kMeadows = 0;

nanommo::Content Content() { return *nanommo::ReadContent(NANOMMO_CONTENT); }

nanommo::protocol::World Seen(uint32_t faction, uint32_t left) {
  nanommo::protocol::World seen;
  seen.set_you(3);
  nanommo::protocol::Player* you = seen.add_players();
  you->set_id(3);
  you->set_faction(faction);
  seen.mutable_battle()->set_left(left);
  return seen;
}

}  // namespace

TEST(Campus, ASwornBotGoesToItsHeraldWhileItsOpen) {
  nanommo::protocol::World seen = Seen(kVictoria, 600);
  nanommo::protocol::Npc* herald = seen.add_npcs();
  herald->set_id(12);
  herald->set_kind(kVictoriasHerald);
  herald->set_drawn_x(-8.0f);
  herald->set_drawn_z(4.5f);

  const std::optional<Errand> march = nanommo::March(Content(), seen, kMeadows);
  ASSERT_TRUE(march);
  EXPECT_EQ(march->kind, Errand::Kind::kMarch);
  EXPECT_EQ(march->herald, 12u);
  EXPECT_FLOAT_EQ(march->x, -8.0f);

  const std::optional<Errand> blind =
      nanommo::March(Content(), Seen(kConcordia, 600), kMeadows);
  ASSERT_TRUE(blind);
  EXPECT_EQ(blind->herald, 0u);
  EXPECT_FLOAT_EQ(blind->z, -7.76f);
}

TEST(Campus, NoBotGoesWhileItsClosedOrUnsworn) {
  const nanommo::Content content = Content();
  EXPECT_FALSE(nanommo::March(content, Seen(kVictoria, 0), kMeadows));
  EXPECT_FALSE(
      nanommo::March(content, Seen(kVictoria, nanommo::kLastMarch), kMeadows));
  EXPECT_FALSE(nanommo::March(content, Seen(0, 600), kMeadows));
  EXPECT_FALSE(
      nanommo::March(content, Seen(kVictoria, 600), nanommo::BattleLand()));
}

TEST(Campus, ACalledBotIsBroughtToItsHeraldFromAfar) {
  const nanommo::Content content = Content();
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  const auto to = [&](int land, float x, float z, int storey) {
    return nanommo::Muster(content, seen, land, x, z, storey);
  };
  ASSERT_TRUE(to(kMeadows, 200.0f, 0.0f, 0));
  EXPECT_FLOAT_EQ(to(kMeadows, 200.0f, 0.0f, 0)->z, -7.76f);
  EXPECT_TRUE(to(kMeadows, -14.0f, -7.0f, 1));
  EXPECT_TRUE(to(1, -14.0f, -7.0f, 0));
  EXPECT_FALSE(to(kMeadows, -14.0f, -7.0f, 0));
  EXPECT_FALSE(to(nanommo::BattleLand(), 200.0f, 0.0f, 0));

  seen.mutable_battle()->set_lobby(nanommo::kOffToTheLobby + 1);
  EXPECT_FALSE(to(1, -14.0f, -7.0f, 0));
}

TEST(Campus, GoesForTheNearestRivalAlive) {
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  const auto add = [&seen](uint32_t id, uint32_t faction, float x) {
    nanommo::protocol::Player* player = seen.add_players();
    player->set_id(id);
    player->set_faction(faction);
    player->set_drawn_x(x);
    return player;
  };
  add(4, kConcordia, 1.0f);
  add(5, 0, 2.0f);
  add(6, kVictoria, 3.0f)->set_motion(nanommo::protocol::MOTION_DEAD);
  add(7, kVictoria, 9.0f);
  EXPECT_EQ(nanommo::FactionOf(seen), kConcordia);
  EXPECT_EQ(nanommo::NearestRival(kConcordia, seen, 0.0f, 0.0f), 7u);
  EXPECT_EQ(nanommo::NearestRival(kVictoria, seen, 0.0f, 0.0f), 4u);
  EXPECT_EQ(nanommo::NearestRival(0, seen, 0.0f, 0.0f), 0u);
}

TEST(Campus, OneBotInTwoDefendsItself) {
  EXPECT_TRUE(nanommo::Defends(1));
  EXPECT_FALSE(nanommo::Defends(2));
  EXPECT_TRUE(nanommo::Defends(301));
}

TEST(Campus, FightsARivalNearFirst) {
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  nanommo::protocol::Player* rival = seen.add_players();
  rival->set_id(7);
  rival->set_faction(kVictoria);
  rival->set_drawn_x(9.0f);
  EXPECT_EQ(
      nanommo::NearestRival(kConcordia, seen, 0.0f, 0.0f, nanommo::kDefend),
      0u);
  rival->set_drawn_x(nanommo::kDefend);
  EXPECT_EQ(
      nanommo::NearestRival(kConcordia, seen, 0.0f, 0.0f, nanommo::kDefend),
      7u);
}

TEST(Campus, GoesForAStandardsBossThatIsntItsFactions) {
  const nanommo::Content content = Content();
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  const auto add = [&seen](uint32_t id, uint32_t faction, uint32_t phase) {
    nanommo::protocol::Monster* monster = seen.add_monsters();
    monster->set_id(id);
    monster->set_faction(faction);
    monster->set_phase(phase);
    return monster;
  };
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 0u);

  add(13, kVictoria, 1);
  add(10, 0, 1);
  add(11, kConcordia, 1);
  add(12, kVictoria, 1)->set_motion(nanommo::protocol::MOTION_DEAD);
  add(14, 0, 0);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 10u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 1, 0, 0), 10u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 2, 0, 0), 13u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 4, 0, 0), 10u);
  EXPECT_EQ(nanommo::Objective(content, kVictoria, seen, 2, 0, 0), 11u);
  EXPECT_EQ(nanommo::Objective(content, 0, seen, 0, 0, 0), 0u);
}

TEST(Campus, EachStandardHasBotsWhoDefendItAndBotsWhoDont) {
  const nanommo::Content content = Content();
  for (const auto& entry : content.factions) {
    const uint32_t faction = entry.first;
    nanommo::protocol::World seen = Seen(faction, 600);
    for (uint32_t id = 10; id < 14; ++id) {
      nanommo::protocol::Monster* warden = seen.add_monsters();
      warden->set_id(id);
      warden->set_phase(1);
    }
    std::set<uint32_t> defended;
    std::set<uint32_t> attacked;
    for (uint32_t number = 1; number <= 100; ++number) {
      if (nanommo::FactionFor(content, number) == faction) {
        (nanommo::Defends(number) ? defended : attacked)
            .insert(nanommo::Objective(content, faction, seen, number, 0, 0));
      }
    }
    const std::set<uint32_t> all = {10, 11, 12, 13};
    EXPECT_EQ(defended, all) << "faction " << faction;
    EXPECT_EQ(attacked, all) << "faction " << faction;
  }
}

TEST(Campus, StormsTheTowersOnceItsFactionHoldsTwoStandards) {
  const nanommo::Content content = Content();
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  const auto add = [&seen](uint32_t id, uint32_t kind, uint32_t faction,
                           float x) {
    nanommo::protocol::Monster* monster = seen.add_monsters();
    monster->set_id(id);
    monster->set_kind(kind);
    monster->set_faction(faction);
    monster->set_drawn_x(x);
    return monster;
  };
  add(10, 5, 0, 0.0f)->set_phase(1);
  add(20, 7, kVictoria, 12.0f);
  add(21, 7, kVictoria, 8.0f)->set_motion(nanommo::protocol::MOTION_DEAD);
  add(22, 7, 2, 20.0f);
  add(23, 7, kConcordia, 1.0f);

  (*seen.mutable_battle()->mutable_points())[1] = kConcordia;
  (*seen.mutable_battle()->mutable_points())[2] = kVictoria;
  EXPECT_EQ(nanommo::Held(kConcordia, seen), 1u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 10u);

  (*seen.mutable_battle()->mutable_points())[3] = kConcordia;
  EXPECT_EQ(nanommo::Held(kConcordia, seen), 2u);
  EXPECT_EQ(nanommo::NearestTower(content, kConcordia, seen, 0, 0), 20u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 20u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 19.0f, 0), 22u);

  seen.mutable_monsters(1)->set_motion(nanommo::protocol::MOTION_DEAD);
  seen.mutable_monsters(3)->set_motion(nanommo::protocol::MOTION_DEAD);
  EXPECT_EQ(nanommo::NearestTower(content, kConcordia, seen, 0, 0), 0u);
  EXPECT_EQ(nanommo::Objective(content, kConcordia, seen, 0, 0, 0), 10u);
}

TEST(Campus, CallsATownShortlyBeforeTheFight) {
  nanommo::protocol::Battle battle;
  EXPECT_FALSE(nanommo::Calls(battle));
  battle.set_left(3000);
  battle.set_lobby(1200);
  EXPECT_FALSE(nanommo::Calls(battle));
  battle.set_lobby(120);
  EXPECT_TRUE(nanommo::Calls(battle));
  battle.set_lobby(0);
  battle.set_left(30);
  EXPECT_FALSE(nanommo::Calls(battle));
}

TEST(Campus, WalksAroundTheLobbyInsideOfItsColumnsInBothDirections) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::campus::Room& room = content.campus.lobby();
  std::mt19937 random(7);
  for (const uint32_t number : {4u, 5u}) {
    float x = 0.0f;
    float z = 5.0f;
    float turned = 0.0f;
    for (int i = 0; i < 40; ++i) {
      const nanommo::Place next =
          nanommo::AroundTheLobby(room, number, x, z, random);
      turned += std::remainder(std::atan2(next.x, next.z) - std::atan2(x, z),
                               2.0f * std::numbers::pi_v<float>);
      EXPECT_LT(std::hypot(next.x, next.z),
                room.ring() - room.column_thickness() / 2.0f - 1.0f);
      x = next.x;
      z = next.z;
    }
    if (number % 2 == 0) {
      EXPECT_GT(turned, 6.0f);
    } else {
      EXPECT_LT(turned, -6.0f);
    }
  }
}
