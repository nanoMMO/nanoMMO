#include "tools/bot/campus.h"

#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <random>
#include <set>
#include <utility>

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

TEST(Campus, GoesForTheCloseStandardsThatOthersHold) {
  const nanommo::Content content = Content();
  EXPECT_FALSE(nanommo::NextGround(content, 0, Seen(0, 600), 0));
  for (const auto& entry : content.factions) {
    const uint32_t faction = entry.first;
    nanommo::protocol::World seen = Seen(faction, 600);
    const nanommo::Place base = *nanommo::BaseOf(content.campus, faction);
    std::set<std::pair<float, float>> defended;
    std::set<std::pair<float, float>> attacked;
    for (uint32_t number = 1; number <= 100; ++number) {
      if (nanommo::FactionFor(content, number) != faction) continue;
      const auto ground = nanommo::NextGround(content, faction, seen, number);
      ASSERT_TRUE(ground);
      EXPECT_FALSE(ground->storm);
      EXPECT_LT(std::hypot(ground->at.x - base.x, ground->at.z - base.z),
                115.0f);
      (nanommo::Defends(number) ? defended : attacked)
          .insert({ground->at.x, ground->at.z});
    }
    EXPECT_EQ(defended.size(), 3u) << "faction " << faction;
    EXPECT_EQ(attacked, defended) << "faction " << faction;
  }
}

TEST(Campus, FightsTheBossOfTheStandardThatItGoesTo) {
  const nanommo::Content content = Content();
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  const auto add = [&seen](uint32_t id, uint32_t faction, uint32_t phase,
                           float x) {
    nanommo::protocol::Monster* monster = seen.add_monsters();
    monster->set_id(id);
    monster->set_faction(faction);
    monster->set_phase(phase);
    monster->set_drawn_x(x);
    return monster;
  };
  const nanommo::Ground ground{.at = {.x = 50.0f, .z = 0.0f}};
  const auto objective = [&](float x) {
    return nanommo::Objective(content, kConcordia, seen, ground, x, 0.0f);
  };
  add(10, 0, 1, 0.0f);
  EXPECT_EQ(objective(0.0f), 0u);
  add(11, kConcordia, 1, 50.0f);
  add(12, kVictoria, 1, 51.0f)->set_motion(nanommo::protocol::MOTION_DEAD);
  add(13, 0, 0, 50.0f);
  EXPECT_EQ(objective(0.0f), 0u);
  add(14, kVictoria, 1, 44.0f);
  EXPECT_EQ(objective(0.0f), 14u);
  EXPECT_EQ(objective(60.0f), 14u);
}

TEST(Campus, StormsTheTowersOnceItsFactionHoldsTwoStandards) {
  const nanommo::Content content = Content();
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  auto& holders = *seen.mutable_battle()->mutable_points();
  auto& towers = *seen.mutable_battle()->mutable_towers();
  towers[kConcordia] = 5;
  towers[2] = 5;
  towers[kVictoria] = 1;
  const auto next = [&](uint32_t number) {
    return *nanommo::NextGround(content, kConcordia, seen, number);
  };
  holders[1] = kConcordia;
  holders[2] = kVictoria;
  EXPECT_EQ(nanommo::Held(kConcordia, seen), 1u);
  EXPECT_FALSE(next(0).storm);

  holders[3] = kConcordia;
  EXPECT_EQ(nanommo::Held(kConcordia, seen), 2u);
  EXPECT_TRUE(next(0).storm);
  for (const uint32_t number : {0, 3, 6, 9}) {
    EXPECT_FLOAT_EQ(next(number).at.x, -95.3f);
  }
  towers[2] = 1;
  EXPECT_FLOAT_EQ(next(0).at.x, 95.3f);
  towers[2] = 0;
  EXPECT_FLOAT_EQ(next(0).at.x, -95.3f);
  towers[kVictoria] = 0;
  EXPECT_FALSE(next(0).storm);
  for (const uint32_t point : {1, 2, 3, 4}) {
    holders[point] = kConcordia;
  }
  EXPECT_FALSE(nanommo::NextGround(content, kConcordia, seen, 0));
}

TEST(Campus, StormsTheNearestTowerThatStands) {
  const nanommo::Content content = Content();
  nanommo::protocol::World seen = Seen(kConcordia, 600);
  const auto add = [&seen](uint32_t id, uint32_t faction, float x) {
    nanommo::protocol::Monster* monster = seen.add_monsters();
    monster->set_id(id);
    monster->set_kind(7);
    monster->set_faction(faction);
    monster->set_drawn_x(x);
    return monster;
  };
  add(20, kVictoria, 12.0f);
  add(21, kVictoria, 8.0f)->set_motion(nanommo::protocol::MOTION_DEAD);
  add(22, 2, 20.0f);
  add(23, kConcordia, 1.0f);
  EXPECT_EQ(nanommo::NearestTower(content, kConcordia, seen, 0, 0), 20u);
  EXPECT_EQ(nanommo::NearestTower(content, kConcordia, seen, 0, 0, 10.0f), 0u);
  const nanommo::Ground base{.at = {.x = 10.0f}, .storm = true};
  const auto objective = [&](float x) {
    return nanommo::Objective(content, kConcordia, seen, base, x, 0.0f);
  };
  EXPECT_EQ(objective(0.0f), 20u);
  EXPECT_EQ(objective(19.0f), 22u);
  EXPECT_EQ(objective(-60.0f), 0u);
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
