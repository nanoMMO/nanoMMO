#include "server/world/field.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/monsters.h"
#include "server/world/world.h"

namespace {
constexpr std::chrono::milliseconds kTick(50);

void RunFor(nanommo::World& world, std::chrono::milliseconds time) {
  for (auto run = std::chrono::milliseconds::zero(); run < time; run += kTick) {
    world.Step(kTick);
  }
}

nanommo::MonsterTable Bosses() {
  return *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Warden"
      level: 10
      max_health: 100
      fight {
        damage: 5
        swing_ms: 900
        hit_ms: 650
        reach: 1.2
        sight: 3
        leash: 5
        wander: 1
      }
      skills {
        id: 1
        name: "Slam"
        size: 3
        telegraph_ms: 2000
        damage: 30
        cooldown_ms: 10000
        range: 1.5
      }
      phases { health: 100 skills: 1 }
    }
    kinds {
      id: 2
      name: "Guardian"
      level: 10
      max_health: 150
      fight {
        damage: 5
        swing_ms: 900
        hit_ms: 650
        reach: 1.2
        sight: 3
        leash: 5
        wander: 1
      }
      skills {
        id: 1
        name: "Slam"
        size: 3
        telegraph_ms: 2000
        damage: 30
        cooldown_ms: 10000
        range: 1.5
      }
      phases { health: 100 skills: 1 }
    }
    kinds {
      id: 3
      name: "Tower"
      level: 10
      max_health: 100
      fight { damage: 5 swing_ms: 1000 hit_ms: 500 reach: 8 }
      look { tower: true height: 6 }
    }
  )pb");
}

nanommo::SkillTable Smite() {
  return *nanommo::ParseSkills(R"pb(
    skills {
      id: 1
      name: "Smite"
      level: 1
      effect { cast_ms: 100 hit_ms: 50 reach: 10 damage: 10 }
    }
  )pb");
}

std::shared_ptr<const nanommo::Content> Field() {
  nanommo::Content content{.items = nanommo::testing::Sword(),
                           .monsters = Bosses(),
                           .skills = nanommo::testing::WithStrike(Smite())};
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 1 name: "Concordia" color: 0x4A90E2FF herald: 7 }
    factions { id: 2 name: "Fortuna" color: 0xE8C547FF herald: 8 }
    factions { id: 3 name: "Victoria" color: 0xC0392BFF herald: 9 }
  )pb");
  nanommo::campus::Point* eagle = content.campus.add_points();
  eagle->set_id(1);
  eagle->set_name("Eagle");
  eagle->set_warden(1);
  eagle->set_guardian(2);
  for (const float x : {-4.5f, 4.5f}) {
    nanommo::campus::Tower* tower = content.campus.add_towers();
    tower->set_faction(1);
    tower->set_x(x);
    tower->set_z(-5.0f);
    tower->set_kind(3);
  }
  return std::make_shared<const nanommo::Content>(std::move(content));
}

constexpr uint32_t kConcordia = 1;
constexpr uint32_t kFortuna = 2;
constexpr uint32_t kVictoria = 3;

class Campus : public nanommo::World {
 public:
  Campus() : World(1, nanommo::Terrain(), Field()) { battlefield().Reset(); }
};

nanommo::Player Sworn(uint32_t faction, float x, float z = 0.0f) {
  return {.name = faction == kConcordia ? "arthur"
                  : faction == kFortuna ? "mordred"
                                        : "gawain",
          .faction = faction,
          .x = x,
          .z = z,
          .land = nanommo::BattleLand(),
          .skills = {1}};
}

entt::entity At(const nanommo::World& world, uint32_t point) {
  entt::entity found = entt::null;
  world.battlefield().field()->units().view<const nanommo::Holds>().each(
      [&](entt::entity unit, const nanommo::Holds& holds) {
        if (holds.point == point) {
          found = unit;
        }
      });
  return found;
}

uint32_t IdAt(const nanommo::World& world, uint32_t point) {
  return world.battlefield()
      .field()
      ->units()
      .get<nanommo::Unit>(At(world, point))
      .id;
}

const nanommo::Monster& BossAt(const nanommo::World& world, uint32_t point) {
  return world.battlefield().field()->units().get<nanommo::Monster>(
      At(world, point));
}

void Strike(nanommo::World& world, uint32_t player, uint32_t unit,
            int times = 1) {
  world.Pick(player, unit);
  for (int blow = 0; blow < times; ++blow) {
    world.UseSkill(player, 1);
    for (int tick = 0; tick < 3; ++tick) {
      world.Step(kTick);
    }
  }
}

void Smite(nanommo::World& world, uint32_t player, int times = 1) {
  Strike(world, player, IdAt(world, 1), times);
}

std::vector<uint32_t> TowersOf(const nanommo::World& world, uint32_t faction) {
  std::vector<uint32_t> towers;
  world.battlefield()
      .field()
      ->units()
      .view<const nanommo::Unit, const nanommo::Tower, const nanommo::Side>()
      .each([&](const nanommo::Unit& unit, const nanommo::Tower&,
                const nanommo::Side& side) {
        if (side.faction == faction) {
          towers.push_back(unit.id);
        }
      });
  std::ranges::sort(towers);
  return towers;
}

const nanommo::Tower& TowerOf(const nanommo::World& world, uint32_t id) {
  return world.battlefield().field()->units().get<nanommo::Tower>(
      world.battlefield().field()->Find(id));
}

bool Razed(const nanommo::World& world, uint32_t id) {
  return world.battlefield().field()->units().all_of<nanommo::Razed>(
      world.battlefield().field()->Find(id));
}

std::vector<std::string> Heard(nanommo::World& world, uint32_t player) {
  std::vector<std::string> heard;
  for (const nanommo::Notice& notice : world.TakeNotices()) {
    if (notice.player == player) {
      heard.push_back(notice.text);
    }
  }
  return heard;
}

}  // namespace

TEST(Field, AStandardGoesToTheFactionThatHurtItsWardenMost) {
  Campus world;
  world.Join(1, Sworn(kConcordia, 4.5f));
  world.Join(2, Sworn(kFortuna, -4.5f));
  EXPECT_EQ(world.battlefield().field()->Holder(1), 0u);

  Smite(world, 1, 6);
  Smite(world, 2, 4);
  EXPECT_EQ(BossAt(world, 1).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.battlefield().field()->Holder(1), kConcordia);
  const std::vector<nanommo::Capture> captures =
      world.battlefield().TakeCaptures();
  ASSERT_EQ(captures.size(), 1u);
  EXPECT_EQ(captures[0].point, 1u);
  EXPECT_EQ(captures[0].from, 0u);
  EXPECT_EQ(captures[0].to, kConcordia);
  const std::vector<std::string> heard = Heard(world, 2);
  EXPECT_EQ(std::ranges::count(heard, "Concordia has taken the Eagle."), 1);
}

TEST(Field, ATieGoesToWhicheverStruckLast) {
  Campus world;
  world.Join(1, Sworn(kConcordia, 4.5f));
  world.Join(2, Sworn(kFortuna, -4.5f));

  Smite(world, 1, 5);
  Smite(world, 2, 5);
  EXPECT_EQ(world.battlefield().field()->Holder(1), kFortuna);

  nanommo::Contest level;
  level.by_faction[kConcordia] = {.health = 50, .last = 9};
  level.by_faction[kFortuna] = {.health = 50, .last = 8};
  EXPECT_EQ(nanommo::Taker(level), kConcordia);
  level.by_faction[kFortuna].health = 51;
  EXPECT_EQ(nanommo::Taker(level), kFortuna);
  EXPECT_EQ(nanommo::Taker({}), 0u);
}

TEST(Field, AFactionsDamageCountsAfterItsPlayersHaveGone) {
  Campus world;
  world.Join(1, Sworn(kConcordia, 4.5f));
  world.Join(2, Sworn(kFortuna, -4.5f));

  Smite(world, 2, 1);
  Smite(world, 1, 6);
  world.Leave(1);
  Smite(world, 2, 3);
  EXPECT_EQ(BossAt(world, 1).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.battlefield().field()->Holder(1), kConcordia);
}

TEST(Field, TheTakersGuardianRisesAtFullHealthOnceTheWardenHasLain) {
  Campus world;
  world.Join(1, Sworn(kConcordia, 4.5f));
  const uint32_t warden = IdAt(world, 1);
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 20, 20));
  Smite(world, 1, 10);
  ASSERT_EQ(world.battlefield().field()->Holder(1), kConcordia);

  RunFor(world, nanommo::Field::kLies - std::chrono::milliseconds(200));
  EXPECT_EQ(IdAt(world, 1), warden);
  EXPECT_EQ(BossAt(world, 1).motion, nanommo::Motion::kDead);

  RunFor(world, std::chrono::milliseconds(400));
  const uint32_t guardian = IdAt(world, 1);
  EXPECT_NE(guardian, warden);
  EXPECT_NE(guardian, skeleton);
  EXPECT_EQ(world.battlefield().field()->Find(warden), entt::null);
  const nanommo::Monster& boss = BossAt(world, 1);
  EXPECT_EQ(boss.kind, 2u);
  EXPECT_EQ(boss.health, 150);
  EXPECT_EQ(boss.x, 0.0f);
  EXPECT_EQ(world.battlefield()
                .field()
                ->units()
                .get<nanommo::Side>(At(world, 1))
                .faction,
            kConcordia);
  EXPECT_NE(
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 20, 20)),
      guardian);
}

TEST(Field, AGuardianFightsItsRivalsAndSparesItsOwn) {
  Campus world;
  world.Join(1, Sworn(kConcordia, 4.5f));
  Smite(world, 1, 10);
  RunFor(world, nanommo::Field::kLies);
  ASSERT_EQ(BossAt(world, 1).kind, 2u);

  world.Join(2, Sworn(kFortuna, -2.0f));
  world.Join(3, Sworn(kConcordia, 1.0f));
  const int whole = world.players().at(3).health;
  RunFor(world, std::chrono::seconds(4));
  EXPECT_EQ(BossAt(world, 1).prey, 2u);
  EXPECT_LT(world.players().at(2).health, whole);
  EXPECT_EQ(world.players().at(3).health, whole);

  Smite(world, 3, 2);
  EXPECT_EQ(BossAt(world, 1).health, 150);
  EXPECT_FALSE(world.battlefield()
                   .field()
                   ->units()
                   .get<nanommo::Contest>(At(world, 1))
                   .by_faction.contains(kConcordia));
  Smite(world, 2, 1);
  EXPECT_EQ(BossAt(world, 1).health, 140);
}

TEST(Field, ARivalBeatingTheGuardianTakesTheStandardFromItsFaction) {
  Campus world;
  world.Join(1, Sworn(kConcordia, 4.5f));
  Smite(world, 1, 10);
  RunFor(world, nanommo::Field::kLies);
  world.battlefield().TakeCaptures();
  world.TakeNotices();

  world.Join(2, Sworn(kFortuna, -4.5f));
  Smite(world, 2, 15);
  EXPECT_EQ(world.battlefield().field()->Holder(1), kFortuna);
  const std::vector<nanommo::Capture> captures =
      world.battlefield().TakeCaptures();
  ASSERT_EQ(captures.size(), 1u);
  EXPECT_EQ(captures[0].from, kConcordia);
  EXPECT_EQ(captures[0].to, kFortuna);
  EXPECT_EQ(
      Heard(world, 1),
      std::vector<std::string>{"Fortuna has taken the Eagle from Concordia."});
}

TEST(Field, ABossThatGoesHomeStartsItsContestAgain) {
  Campus world;
  world.Join(1, Sworn(kConcordia, 4.5f));
  world.Join(2, Sworn(kFortuna, -4.5f));

  Smite(world, 1, 6);
  world.Leave(1);
  RunFor(world, std::chrono::seconds(3));
  EXPECT_EQ(BossAt(world, 1).health, 100);
  EXPECT_TRUE(world.battlefield()
                  .field()
                  ->units()
                  .get<nanommo::Contest>(At(world, 1))
                  .by_faction.empty());

  Smite(world, 2, 10);
  EXPECT_EQ(world.battlefield().field()->Holder(1), kFortuna);
}

TEST(Field, StartsAgainWithEachOpening) {
  Campus world;
  world.Join(1, Sworn(kConcordia, 4.5f));
  Smite(world, 1, 10);
  RunFor(world, nanommo::Field::kLies);
  const uint32_t guardian = IdAt(world, 1);

  world.battlefield().Reset();
  EXPECT_EQ(world.battlefield().field()->Holder(1), 0u);
  EXPECT_TRUE(world.battlefield().field()->holders().empty());
  EXPECT_NE(IdAt(world, 1), guardian);
  EXPECT_EQ(BossAt(world, 1).kind, 1u);
  EXPECT_EQ(BossAt(world, 1).health, 100);
}

TEST(Field, OnlyTheBattleLandHasOne) {
  const nanommo::World meadows(1, nanommo::Terrain(), Field());
  EXPECT_EQ(meadows.battlefield().field(), nullptr);
}

TEST(Field, ATowerFallsToTheFactionThatHurtItMost) {
  Campus world;
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  world.Join(3, Sworn(kVictoria, -4.5f, -1.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];

  Strike(world, 2, tower, 6);
  Strike(world, 3, tower, 4);
  EXPECT_TRUE(Razed(world, tower));
  const std::vector<nanommo::Razing> razings =
      world.battlefield().TakeRazings();
  ASSERT_EQ(razings.size(), 1u);
  EXPECT_EQ(razings[0].from, kConcordia);
  EXPECT_EQ(razings[0].to, kFortuna);
  EXPECT_FALSE(razings[0].last);
  EXPECT_EQ(std::ranges::count(Heard(world, 3),
                               "Fortuna has taken a tower of Concordia."),
            1);
  const std::vector<nanommo::Event> events = world.TakeEvents();
  const auto taken = std::ranges::find(events, nanommo::Event::Kind::kTower,
                                       &nanommo::Event::kind);
  ASSERT_NE(taken, events.end());
  EXPECT_EQ(taken->player, "mordred");
  EXPECT_EQ(taken->faction, kFortuna);
  EXPECT_EQ(taken->z, -5.0f);
}

TEST(Field, ARazedTowerStaysDownAsADeadMonster) {
  Campus world;
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  Strike(world, 2, tower, 10);
  ASSERT_TRUE(Razed(world, tower));

  RunFor(world, nanommo::Field::kMends + std::chrono::seconds(5));
  EXPECT_TRUE(Razed(world, tower));
  EXPECT_EQ(TowerOf(world, tower).health, 0);
  world.Pick(2, tower);
  world.UseSkill(2, 1);
  world.Step(kTick);
  EXPECT_NE(world.players().at(2).motion, nanommo::Motion::kSkill);
  const nanommo::protocol::Monster shown =
      nanommo::ToProtocol(tower, TowerOf(world, tower), true);
  EXPECT_EQ(shown.id(), tower);
  EXPECT_EQ(shown.kind(), 3u);
  EXPECT_EQ(shown.motion(), nanommo::protocol::MOTION_DEAD);
  EXPECT_EQ(shown.health(), 0u);
  EXPECT_EQ(shown.max_health(), 100u);
  const uint32_t other = TowersOf(world, kConcordia)[1];
  EXPECT_EQ(nanommo::ToProtocol(other, TowerOf(world, other), false).motion(),
            nanommo::protocol::MOTION_IDLE);
}

TEST(Field, ATowersOwnFactionCantHurtIt) {
  Campus world;
  world.Join(1, Sworn(kConcordia, -4.5f, -1.0f));
  world.Join(2, Sworn(kFortuna, 4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];

  Strike(world, 1, tower, 3);
  EXPECT_EQ(TowerOf(world, tower).health, 100);
  EXPECT_TRUE(
      world.battlefield()
          .field()
          ->units()
          .get<nanommo::Contest>(world.battlefield().field()->Find(tower))
          .by_faction.empty());
  Strike(world, 2, tower, 1);
  EXPECT_EQ(TowerOf(world, tower).health, 90);
}

TEST(Field, ATowerThrowsAtThePlayersWhoHitIt) {
  Campus world;
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  world.Join(3, Sworn(kVictoria, -3.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  const int whole = world.players().at(2).health;
  RunFor(world, std::chrono::seconds(2));
  EXPECT_EQ(world.players().at(2).health, whole);

  Strike(world, 2, tower);
  const nanommo::protocol::Monster shown =
      nanommo::ToProtocol(tower, TowerOf(world, tower), false);
  EXPECT_EQ(shown.motion(), nanommo::protocol::MOTION_ATTACK);
  EXPECT_EQ(shown.target(), 2u);
  EXPECT_FLOAT_EQ(shown.yaw(), 0.0f);
  world.TakeEvents();
  RunFor(world, std::chrono::milliseconds(300));
  EXPECT_EQ(world.players().at(2).health, whole);
  RunFor(world, std::chrono::milliseconds(200));
  EXPECT_LT(world.players().at(2).health, whole);
  EXPECT_EQ(world.players().at(3).health, whole);
  const std::vector<nanommo::Event> events = world.TakeEvents();
  const auto hurt = std::ranges::find(events, nanommo::Event::Kind::kHurt,
                                      &nanommo::Event::kind);
  ASSERT_NE(hurt, events.end());
  EXPECT_EQ(hurt->player_id, 2u);
  EXPECT_EQ(hurt->monster, 3u);

  RunFor(world, nanommo::Field::kAnswers + std::chrono::seconds(1));
  EXPECT_EQ(TowerOf(world, tower).target, 0u);
  EXPECT_EQ(nanommo::ToProtocol(tower, TowerOf(world, tower), false).motion(),
            nanommo::protocol::MOTION_IDLE);
}

TEST(Field, ATowerPicksAmongItsAttackersInReach) {
  Campus world;
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  world.Join(3, Sworn(kVictoria, -3.5f, -2.0f));
  world.Join(4, Sworn(kFortuna, -4.5f, 4.5f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  std::set<uint32_t> targets;
  for (const uint32_t player : {4u, 2u, 3u}) {
    Strike(world, player, tower);
    targets.insert(TowerOf(world, tower).target);
  }
  EXPECT_EQ(targets, (std::set<uint32_t>{0, 2}));
  for (int second = 0; second < 5; ++second) {
    RunFor(world, std::chrono::seconds(1));
    targets.insert(TowerOf(world, tower).target);
  }
  EXPECT_EQ(targets, (std::set<uint32_t>{0, 2, 3}));
}

TEST(Field, ATowerStopsOnceItsTargetLeavesOrItFalls) {
  Campus world;
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  world.Join(3, Sworn(kFortuna, 4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  const uint32_t other = TowersOf(world, kConcordia)[1];
  Strike(world, 2, tower);
  ASSERT_EQ(TowerOf(world, tower).target, 2u);
  world.Leave(2);
  RunFor(world, std::chrono::seconds(2));
  EXPECT_EQ(TowerOf(world, tower).target, 0u);

  Strike(world, 3, other, 10);
  ASSERT_TRUE(Razed(world, other));
  const nanommo::protocol::Monster shown =
      nanommo::ToProtocol(other, TowerOf(world, other), true);
  EXPECT_EQ(shown.motion(), nanommo::protocol::MOTION_DEAD);
  EXPECT_EQ(shown.target(), 0u);
  const int left = world.players().at(3).health;
  RunFor(world, std::chrono::seconds(1));
  EXPECT_GE(world.players().at(3).health, left);
}

TEST(Field, ATowerMendsAMinuteAfterItsLastBlowAndNotBefore) {
  Campus world;
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  const auto contest = [&] {
    return world.battlefield()
        .field()
        ->units()
        .get<nanommo::Contest>(world.battlefield().field()->Find(tower))
        .by_faction;
  };

  Strike(world, 2, tower, 3);
  RunFor(world, nanommo::Field::kMends - std::chrono::seconds(2));
  EXPECT_EQ(TowerOf(world, tower).health, 70);
  Strike(world, 2, tower, 1);
  RunFor(world, nanommo::Field::kMends - std::chrono::seconds(2));
  EXPECT_EQ(TowerOf(world, tower).health, 60);
  EXPECT_EQ(contest().at(kFortuna).health, 40);

  RunFor(world, std::chrono::seconds(3));
  EXPECT_EQ(TowerOf(world, tower).health, 100);
  EXPECT_TRUE(contest().empty());
}

TEST(Field, TheLastTowerOfABaseBreaksIt) {
  Campus world;
  world.Join(2, Sworn(kFortuna, 4.5f, -2.0f));
  const std::vector<uint32_t> towers = TowersOf(world, kConcordia);
  ASSERT_EQ(towers.size(), 2u);
  EXPECT_EQ(world.battlefield().field()->Standing().at(kConcordia), 2u);

  Strike(world, 2, towers[0], 10);
  EXPECT_EQ(world.battlefield().field()->Standing().at(kConcordia), 1u);
  Strike(world, 2, towers[1], 10);
  EXPECT_EQ(world.battlefield().field()->Standing().at(kConcordia), 0u);
  const std::vector<nanommo::Razing> razings =
      world.battlefield().TakeRazings();
  ASSERT_EQ(razings.size(), 2u);
  EXPECT_FALSE(razings[0].last);
  EXPECT_TRUE(razings[1].last);
  EXPECT_EQ(Heard(world, 2),
            (std::vector<std::string>{
                "Fortuna has taken a tower of Concordia.",
                "Fortuna has taken the last tower of Concordia."}));
}

TEST(Field, EveryTowerStandsAgainWithEachOpening) {
  Campus world;
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  Strike(world, 2, tower, 10);
  ASSERT_TRUE(Razed(world, tower));

  world.battlefield().Reset();
  const std::vector<uint32_t> towers = TowersOf(world, kConcordia);
  ASSERT_EQ(towers.size(), 2u);
  EXPECT_NE(towers[0], tower);
  EXPECT_NE(towers[1], tower);
  for (const uint32_t id : towers) {
    EXPECT_FALSE(Razed(world, id));
    EXPECT_EQ(TowerOf(world, id).health, 100);
  }
  EXPECT_EQ(world.battlefield().field()->Standing().at(kConcordia), 2u);
}

TEST(Field, TheScoreAddsUp) {
  Campus world;
  nanommo::Player victim = Sworn(kConcordia, 4.5f);
  victim.health = 10;
  world.Join(1, victim);
  world.Join(2, Sworn(kFortuna, -4.5f));
  world.Join(3, Sworn(kFortuna, 4.5f, -2.0f));
  EXPECT_TRUE(world.battlefield().field()->score().empty());

  world.Pick(2, 0, 1);
  world.UseSkill(2, 1);
  RunFor(world, std::chrono::milliseconds(150));
  ASSERT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.battlefield().field()->score().at(kFortuna), 1u);

  Smite(world, 2, 10);
  ASSERT_EQ(world.battlefield().field()->Holder(1), kFortuna);
  EXPECT_EQ(world.battlefield().field()->score().at(kFortuna), 11u);

  const std::vector<uint32_t> towers = TowersOf(world, kConcordia);
  Strike(world, 3, towers[0], 10);
  EXPECT_EQ(world.battlefield().field()->score().at(kFortuna), 36u);
  Strike(world, 3, towers[1], 10);
  EXPECT_EQ(world.battlefield().field()->score(),
            (std::map<uint32_t, uint32_t>{{kFortuna, 111}}));

  world.battlefield().Reset();
  EXPECT_TRUE(world.battlefield().field()->score().empty());
}

TEST(Field, ALobbyIsARoomOfWallsWithColumnsRoundItsMiddle) {
  nanommo::campus::Room room;
  room.set_sides(6);
  room.set_size(30.0f);
  room.set_wall_thickness(1.2f);
  room.set_columns(6);
  room.set_ring(11.0f);
  room.set_column_thickness(2.2f);
  const nanommo::Built built = nanommo::RoomOf(room);

  ASSERT_EQ(built.walls.size(), 6u);
  for (const nanommo::Wall& wall : built.walls) {
    EXPECT_NEAR(std::hypot(wall.from.x, wall.from.z), 30.0f, 1e-3f);
    EXPECT_NEAR(std::hypot(wall.to.x, wall.to.z), 30.0f, 1e-3f);
    EXPECT_FLOAT_EQ(wall.thickness, 1.2f);
  }
  ASSERT_EQ(built.columns.size(), 6u);
  for (const nanommo::Column& column : built.columns) {
    EXPECT_NEAR(std::hypot(column.at.x, column.at.z), 11.0f, 1e-3f);
    EXPECT_FLOAT_EQ(column.radius, 1.1f);
  }
  const nanommo::Wall& wall = built.walls.front();
  EXPECT_FALSE(nanommo::Blocks(built, 0.0f, 0.0f));
  EXPECT_TRUE(nanommo::Blocks(built, (wall.from.x + wall.to.x) / 2.0f,
                              (wall.from.z + wall.to.z) / 2.0f));
  EXPECT_TRUE(nanommo::Blocks(built, built.columns.front().at.x,
                              built.columns.front().at.z));

  room.set_sides(2);
  EXPECT_TRUE(nanommo::RoomOf(room).walls.empty());
  EXPECT_TRUE(nanommo::RoomOf(room).columns.empty());
}
