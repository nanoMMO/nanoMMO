#include "server/world/field.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "common/content/content.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "gtest/gtest.h"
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

// The test field's Eagle standard, in the middle, has a warden (100 health) and
// guardian (150) that slam all round from 1.5 m for 2 s, with 3 m sight and a 5
// m leash, and Concordia has two towers of 100 at the southern corners.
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
      look { tower: true height: 6 }
    }
  )pb");
}

// A blow of ten at the unit the player picked, from up to ten metres, which
// they can use again as soon as it's over.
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

// A world of Campus Martius's field, with its warden at the Eagle.
nanommo::World Campus() {
  nanommo::World world(1, nanommo::Terrain(), Field());
  world.ResetField();
  return world;
}

// A player sworn to the faction, there, who knows Smite.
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

// The unit at the standard, by its entity, and the id the clients know it by.
entt::entity At(const nanommo::World& world, uint32_t point) {
  entt::entity found = entt::null;
  world.field()->units().view<const nanommo::Holds>().each(
      [&](entt::entity unit, const nanommo::Holds& holds) {
        if (holds.point == point) {
          found = unit;
        }
      });
  return found;
}

uint32_t IdAt(const nanommo::World& world, uint32_t point) {
  return world.field()->units().get<nanommo::Unit>(At(world, point)).id;
}

const nanommo::Monster& BossAt(const nanommo::World& world, uint32_t point) {
  return world.field()->units().get<nanommo::Monster>(At(world, point));
}

// The player picks the unit by the id the clients know it by, and smites it,
// so many times over.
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

// The same at the Eagle's boss.
void Smite(nanommo::World& world, uint32_t player, int times = 1) {
  Strike(world, player, IdAt(world, 1), times);
}

// The faction's towers, by the ids the clients know them by, in the order of
// the campus file.
std::vector<uint32_t> TowersOf(const nanommo::World& world, uint32_t faction) {
  std::vector<uint32_t> towers;
  world.field()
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
  return world.field()->units().get<nanommo::Tower>(world.field()->Find(id));
}

bool Razed(const nanommo::World& world, uint32_t id) {
  return world.field()->units().all_of<nanommo::Razed>(world.field()->Find(id));
}

// The lines the player's heard since the last time, among everyone's.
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
  // Either side of it, out of its sight, and within its leash.
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, 4.5f));
  world.Join(2, Sworn(kFortuna, -4.5f));
  EXPECT_EQ(world.field()->Holder(1), 0u);

  // Concordia takes 60 of its 100, and Fortuna the last 40, with the blow
  // that kills it, and Concordia has the Eagle.
  Smite(world, 1, 6);
  Smite(world, 2, 4);
  EXPECT_EQ(BossAt(world, 1).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.field()->Holder(1), kConcordia);
  const std::vector<nanommo::Capture> captures = world.TakeCaptures();
  ASSERT_EQ(captures.size(), 1u);
  EXPECT_EQ(captures[0].point, 1u);
  EXPECT_EQ(captures[0].from, 0u);
  EXPECT_EQ(captures[0].to, kConcordia);
  // Which both hear, once.
  const std::vector<std::string> heard = Heard(world, 2);
  EXPECT_EQ(std::ranges::count(heard, "Concordia has taken the Eagle."), 1);
}

TEST(Field, ATieGoesToWhicheverStruckLast) {
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, 4.5f));
  world.Join(2, Sworn(kFortuna, -4.5f));

  // Fifty each, and Fortuna strikes last.
  Smite(world, 1, 5);
  Smite(world, 2, 5);
  EXPECT_EQ(world.field()->Holder(1), kFortuna);

  // As Taker has it, with Concordia last.
  nanommo::Contest level;
  level.by_faction[kConcordia] = {.health = 50, .last = 9};
  level.by_faction[kFortuna] = {.health = 50, .last = 8};
  EXPECT_EQ(nanommo::Taker(level), kConcordia);
  level.by_faction[kFortuna].health = 51;
  EXPECT_EQ(nanommo::Taker(level), kFortuna);
  EXPECT_EQ(nanommo::Taker({}), 0u);
}

TEST(Field, AFactionsDamageCountsAfterItsPlayersHaveGone) {
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, 4.5f));
  world.Join(2, Sworn(kFortuna, -4.5f));

  // Fortuna's in the fight first, so the warden keeps fighting as Concordia,
  // who took more, leaves.
  Smite(world, 2, 1);
  Smite(world, 1, 6);
  world.Leave(1);
  Smite(world, 2, 3);
  EXPECT_EQ(BossAt(world, 1).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.field()->Holder(1), kConcordia);
}

TEST(Field, TheTakersGuardianRisesAtFullHealthOnceTheWardenHasLain) {
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, 4.5f));
  const uint32_t warden = IdAt(world, 1);
  const uint32_t skeleton =
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 20, 20));
  Smite(world, 1, 10);
  ASSERT_EQ(world.field()->Holder(1), kConcordia);

  // It lies dead for five seconds, and its standard's held meanwhile.
  RunFor(world, nanommo::Field::kLies - std::chrono::milliseconds(200));
  EXPECT_EQ(IdAt(world, 1), warden);
  EXPECT_EQ(BossAt(world, 1).motion, nanommo::Motion::kDead);

  // And then Concordia's guardian rises there, whole, by an id that was
  // nobody's, the warden's or a monster's.
  RunFor(world, std::chrono::milliseconds(400));
  const uint32_t guardian = IdAt(world, 1);
  EXPECT_NE(guardian, warden);
  EXPECT_NE(guardian, skeleton);
  EXPECT_EQ(world.field()->Find(warden), entt::null);
  const nanommo::Monster& boss = BossAt(world, 1);
  EXPECT_EQ(boss.kind, 2u);
  EXPECT_EQ(boss.health, 150);
  EXPECT_FLOAT_EQ(boss.x, 0.0f);
  EXPECT_EQ(world.field()->units().get<nanommo::Side>(At(world, 1)).faction,
            kConcordia);
  EXPECT_NE(
      world.Spawn(nanommo::MonsterOf(nanommo::testing::Skeleton(), 20, 20)),
      guardian);
}

TEST(Field, AGuardianFightsItsRivalsAndSparesItsOwn) {
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, 4.5f));
  Smite(world, 1, 10);
  RunFor(world, nanommo::Field::kLies);
  ASSERT_EQ(BossAt(world, 1).kind, 2u);

  // Concordia's beside it, and Fortuna's a little further, both in its sight:
  // it goes for Fortuna's, and its slam lands on him alone.
  world.Join(2, Sworn(kFortuna, -2.0f));
  world.Join(3, Sworn(kConcordia, 1.0f));
  const int whole = world.players().at(3).health;
  RunFor(world, std::chrono::seconds(4));
  EXPECT_EQ(BossAt(world, 1).prey, 2u);
  EXPECT_LT(world.players().at(2).health, whole);
  EXPECT_EQ(world.players().at(3).health, whole);

  // Concordia's own can't hurt it, nor take it: their smite isn't used, as
  // nothing they may hurt is picked.
  Smite(world, 3, 2);
  EXPECT_EQ(BossAt(world, 1).health, 150);
  EXPECT_FALSE(world.field()
                   ->units()
                   .get<nanommo::Contest>(At(world, 1))
                   .by_faction.contains(kConcordia));
  // Its rival's can.
  Smite(world, 2, 1);
  EXPECT_EQ(BossAt(world, 1).health, 140);
}

TEST(Field, ARivalBeatingTheGuardianTakesTheStandardFromItsFaction) {
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, 4.5f));
  Smite(world, 1, 10);
  RunFor(world, nanommo::Field::kLies);
  world.TakeCaptures();
  world.TakeNotices();

  world.Join(2, Sworn(kFortuna, -4.5f));
  Smite(world, 2, 15);
  EXPECT_EQ(world.field()->Holder(1), kFortuna);
  const std::vector<nanommo::Capture> captures = world.TakeCaptures();
  ASSERT_EQ(captures.size(), 1u);
  EXPECT_EQ(captures[0].from, kConcordia);
  EXPECT_EQ(captures[0].to, kFortuna);
  EXPECT_EQ(
      Heard(world, 1),
      std::vector<std::string>{"Fortuna has taken the Eagle from Concordia."});
}

TEST(Field, ABossThatGoesHomeStartsItsContestAgain) {
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, 4.5f));
  world.Join(2, Sworn(kFortuna, -4.5f));

  // Concordia hurts it and goes, and with nobody left who has, it goes home
  // healed, and forgets what Concordia took.
  Smite(world, 1, 6);
  world.Leave(1);
  RunFor(world, std::chrono::seconds(3));
  EXPECT_EQ(BossAt(world, 1).health, 100);
  EXPECT_TRUE(world.field()
                  ->units()
                  .get<nanommo::Contest>(At(world, 1))
                  .by_faction.empty());

  // So Fortuna's ten blows take it for Fortuna.
  Smite(world, 2, 10);
  EXPECT_EQ(world.field()->Holder(1), kFortuna);
}

TEST(Field, StartsAgainWithEachOpening) {
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, 4.5f));
  Smite(world, 1, 10);
  RunFor(world, nanommo::Field::kLies);
  const uint32_t guardian = IdAt(world, 1);

  // Each standard's warden's back, whole, by a new id, and nobody holds it.
  world.ResetField();
  EXPECT_EQ(world.field()->Holder(1), 0u);
  EXPECT_TRUE(world.field()->holders().empty());
  EXPECT_NE(IdAt(world, 1), guardian);
  EXPECT_EQ(BossAt(world, 1).kind, 1u);
  EXPECT_EQ(BossAt(world, 1).health, 100);
}

TEST(Field, OnlyTheBattleLandHasOne) {
  const nanommo::World meadows(1, nanommo::Terrain(), Field());
  EXPECT_EQ(meadows.field(), nullptr);
}

TEST(Field, ATowerFallsToTheFactionThatHurtItMost) {
  nanommo::World world = Campus();
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  world.Join(3, Sworn(kVictoria, -4.5f, -1.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];

  // Fortuna takes 60 of its 100, and Victoria the last 40, with the blow that
  // fells it, and Fortuna has taken it.
  Strike(world, 2, tower, 6);
  Strike(world, 3, tower, 4);
  EXPECT_TRUE(Razed(world, tower));
  const std::vector<nanommo::Razing> razings = world.TakeRazings();
  ASSERT_EQ(razings.size(), 1u);
  EXPECT_EQ(razings[0].from, kConcordia);
  EXPECT_EQ(razings[0].to, kFortuna);
  EXPECT_FALSE(razings[0].last);
  EXPECT_EQ(std::ranges::count(Heard(world, 3),
                               "Fortuna has taken a tower of Concordia."),
            1);
  // Which goes to the analytics, by Fortuna's who struck it.
  const std::vector<nanommo::Event> events = world.TakeEvents();
  const auto taken = std::ranges::find(events, nanommo::Event::Kind::kTower,
                                       &nanommo::Event::kind);
  ASSERT_NE(taken, events.end());
  EXPECT_EQ(taken->player, "mordred");
  EXPECT_EQ(taken->faction, kFortuna);
  EXPECT_FLOAT_EQ(taken->z, -5.0f);
}

TEST(Field, ARazedTowerStaysDownAsADeadMonster) {
  nanommo::World world = Campus();
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  Strike(world, 2, tower, 10);
  ASSERT_TRUE(Razed(world, tower));

  // Past its mending, it's still down, it can't be picked to run up to, and
  // it goes to the clients as a monster of its kind that's dead.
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
  // Its twin, standing.
  const uint32_t other = TowersOf(world, kConcordia)[1];
  EXPECT_EQ(nanommo::ToProtocol(other, TowerOf(world, other), false).motion(),
            nanommo::protocol::MOTION_IDLE);
}

TEST(Field, ATowersOwnFactionCantHurtIt) {
  nanommo::World world = Campus();
  world.Join(1, Sworn(kConcordia, -4.5f, -1.0f));
  world.Join(2, Sworn(kFortuna, 4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];

  // Concordia's blows don't land on it, nor count.
  Strike(world, 1, tower, 3);
  EXPECT_EQ(TowerOf(world, tower).health, 100);
  EXPECT_TRUE(world.field()
                  ->units()
                  .get<nanommo::Contest>(world.field()->Find(tower))
                  .by_faction.empty());
  // Fortuna's do.
  Strike(world, 2, tower, 1);
  EXPECT_EQ(TowerOf(world, tower).health, 90);
}

TEST(Field, ATowerMendsAMinuteAfterItsLastBlowAndNotBefore) {
  nanommo::World world = Campus();
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  const auto contest = [&] {
    return world.field()
        ->units()
        .get<nanommo::Contest>(world.field()->Find(tower))
        .by_faction;
  };

  // Each blow starts its wait again.
  Strike(world, 2, tower, 3);
  RunFor(world, nanommo::Field::kMends - std::chrono::seconds(2));
  EXPECT_EQ(TowerOf(world, tower).health, 70);
  Strike(world, 2, tower, 1);
  RunFor(world, nanommo::Field::kMends - std::chrono::seconds(2));
  EXPECT_EQ(TowerOf(world, tower).health, 60);
  EXPECT_EQ(contest().at(kFortuna).health, 40);

  // A minute after the last, it's whole, and what Fortuna took is forgotten.
  RunFor(world, std::chrono::seconds(3));
  EXPECT_EQ(TowerOf(world, tower).health, 100);
  EXPECT_TRUE(contest().empty());
}

TEST(Field, TheLastTowerOfABaseBreaksIt) {
  nanommo::World world = Campus();
  world.Join(2, Sworn(kFortuna, 4.5f, -2.0f));
  const std::vector<uint32_t> towers = TowersOf(world, kConcordia);
  ASSERT_EQ(towers.size(), 2u);
  EXPECT_EQ(world.field()->Standing().at(kConcordia), 2u);

  Strike(world, 2, towers[0], 10);
  EXPECT_EQ(world.field()->Standing().at(kConcordia), 1u);
  Strike(world, 2, towers[1], 10);
  EXPECT_EQ(world.field()->Standing().at(kConcordia), 0u);
  const std::vector<nanommo::Razing> razings = world.TakeRazings();
  ASSERT_EQ(razings.size(), 2u);
  EXPECT_FALSE(razings[0].last);
  EXPECT_TRUE(razings[1].last);
  EXPECT_EQ(Heard(world, 2),
            (std::vector<std::string>{
                "Fortuna has taken a tower of Concordia.",
                "Fortuna has taken the last tower of Concordia."}));
}

TEST(Field, EveryTowerStandsAgainWithEachOpening) {
  nanommo::World world = Campus();
  world.Join(2, Sworn(kFortuna, -4.5f, -2.0f));
  const uint32_t tower = TowersOf(world, kConcordia)[0];
  Strike(world, 2, tower, 10);
  ASSERT_TRUE(Razed(world, tower));

  // Whole, by new ids.
  world.ResetField();
  const std::vector<uint32_t> towers = TowersOf(world, kConcordia);
  ASSERT_EQ(towers.size(), 2u);
  EXPECT_NE(towers[0], tower);
  EXPECT_NE(towers[1], tower);
  for (const uint32_t id : towers) {
    EXPECT_FALSE(Razed(world, id));
    EXPECT_EQ(TowerOf(world, id).health, 100);
  }
  EXPECT_EQ(world.field()->Standing().at(kConcordia), 2u);
}

TEST(Field, TheScoreAddsUp) {
  nanommo::World world = Campus();
  nanommo::Player victim = Sworn(kConcordia, 4.5f);
  victim.health = 10;
  world.Join(1, victim);
  world.Join(2, Sworn(kFortuna, -4.5f));
  world.Join(3, Sworn(kFortuna, 4.5f, -2.0f));
  EXPECT_TRUE(world.field()->score().empty());

  // A rival killed is one.
  world.Pick(2, 0, 1);
  world.UseSkill(2, 1);
  RunFor(world, std::chrono::milliseconds(150));
  ASSERT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);
  EXPECT_EQ(world.field()->score().at(kFortuna), 1u);

  // A standard is ten.
  Smite(world, 2, 10);
  ASSERT_EQ(world.field()->Holder(1), kFortuna);
  EXPECT_EQ(world.field()->score().at(kFortuna), 11u);

  // A tower is twenty-five, and the last of a base fifty more.
  const std::vector<uint32_t> towers = TowersOf(world, kConcordia);
  Strike(world, 3, towers[0], 10);
  EXPECT_EQ(world.field()->score().at(kFortuna), 36u);
  Strike(world, 3, towers[1], 10);
  EXPECT_EQ(world.field()->score(),
            (std::map<uint32_t, uint32_t>{{kFortuna, 111}}));

  // And each opening starts again from none.
  world.ResetField();
  EXPECT_TRUE(world.field()->score().empty());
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
  // Its middle is open, its walls and columns hold players in and out.
  const nanommo::Wall& wall = built.walls.front();
  EXPECT_FALSE(nanommo::Blocks(built, 0.0f, 0.0f));
  EXPECT_TRUE(nanommo::Blocks(built, (wall.from.x + wall.to.x) / 2.0f,
                              (wall.from.z + wall.to.z) / 2.0f));
  EXPECT_TRUE(nanommo::Blocks(built, built.columns.front().at.x,
                              built.columns.front().at.z));

  // Two sides make no room.
  room.set_sides(2);
  EXPECT_TRUE(nanommo::RoomOf(room).walls.empty());
  EXPECT_TRUE(nanommo::RoomOf(room).columns.empty());
}
