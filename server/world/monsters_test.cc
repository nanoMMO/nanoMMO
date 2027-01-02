#include "server/world/monsters.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <numbers>
#include <random>
#include <set>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/id_map.h"
#include "server/world/walking.h"
#include "server/world/world.h"

namespace {
constexpr std::chrono::milliseconds kTick(50);

}

TEST(Monsters, RestsThenWalks) {
  std::mt19937 random(7);
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  monster.rest = std::chrono::seconds(1);

  for (int tick = 0; tick < 19; ++tick) {
    nanommo::Wander(monster, {}, {}, nanommo::Terrain(), kTick, random);
  }
  EXPECT_EQ(monster.motion, nanommo::Motion::kIdle);
  nanommo::Wander(monster, {}, {}, nanommo::Terrain(), kTick, random);
  EXPECT_EQ(monster.motion, nanommo::Motion::kWalk);
}

TEST(Monsters, StaysNearHomeAndOnTheBoard) {
  std::mt19937 random(7);
  const nanommo::Terrain board;
  const float corner = board.edge();
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), corner, corner);
  monster.home_x = corner;
  monster.home_z = corner;

  for (int tick = 0; tick < 20 * 600; ++tick) {
    nanommo::Wander(monster, {}, {}, board, kTick, random);
    ASSERT_LE(std::hypot(monster.x - corner, monster.z - corner),
              monster.wander + 0.001f);
    ASSERT_LE(monster.x, corner);
    ASSERT_LE(monster.z, corner);
  }
}

TEST(Monsters, StrollsRoundAPlayerAndWalksOffOne) {
  std::mt19937 random(7);
  const nanommo::Terrain board;
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  monster.reach = 3.2f;
  const float room = nanommo::RoomOf(monster);
  const nanommo::IdMap<nanommo::Player> players = {{1, {.x = 1.0f}}};

  bool off = false;
  for (int tick = 0; tick < 20 * 600; ++tick) {
    nanommo::Wander(monster, players, {1}, board, kTick, random);
    const float apart = nanommo::DistanceBetween(nanommo::At(monster),
                                                 nanommo::At(players.at(1)));
    ASSERT_TRUE(!off || apart >= room);
    off = off || apart >= room;
  }
  EXPECT_TRUE(off);
}

TEST(Monsters, WalksAnArcWithATurnRate) {
  std::mt19937 random(7);
  const nanommo::Terrain board;
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  monster.wander = 8.0f;
  monster.turn_rate = 0.5f;
  const float seconds = std::chrono::duration<float>(kTick).count();

  int walks = 0;
  for (int tick = 0; tick < 20 * 600; ++tick) {
    const nanommo::Monster before = monster;
    nanommo::Wander(monster, {}, {}, board, kTick, random);
    ASSERT_LE(std::abs(std::remainder(monster.yaw - before.yaw,
                                      2.0f * std::numbers::pi_v<float>)),
              monster.turn_rate * seconds + 1e-4f);
    walks += before.motion == nanommo::Motion::kWalk &&
                     monster.motion == nanommo::Motion::kIdle
                 ? 1
                 : 0;
  }
  EXPECT_GT(walks, 30);
}

TEST(Monsters, TurnsOnTheSpotWhereItIsHeldUp) {
  std::mt19937 random(7);
  const nanommo::Terrain board;
  const float edge = board.edge();
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), edge, 0.0f);
  monster.motion = nanommo::Motion::kWalk;
  monster.yaw = std::numbers::pi_v<float> / 2.0f;
  monster.turn_rate = 1.0f;
  monster.target_x = edge - 8.0f;
  monster.target_z = 0.0f;

  for (int tick = 0; tick < 20 * 8; ++tick) {
    nanommo::Wander(monster, {}, {}, board, kTick, random);
  }

  EXPECT_LT(monster.x.metres(), edge - 3.0f);
}

TEST(Monsters, LeavesPlayersAloneWhenPeaceful) {
  const nanommo::Terrain board;
  nanommo::monsters::Kind kind = nanommo::testing::Skeleton();
  const nanommo::IdMap<nanommo::Player> players = {{1, {.x = 1.0f}}};
  EXPECT_EQ(
      nanommo::Spot(nanommo::MonsterOf(kind, 0.0f, 0.0f), players, {1}, board),
      1u);

  kind.set_peaceful(true);

  EXPECT_EQ(
      nanommo::Spot(nanommo::MonsterOf(kind, 0.0f, 0.0f), players, {1}, board),
      0u);
}

TEST(Monsters, TakesNoDamageWhenPeaceful) {
  const nanommo::SkillTable skills = *nanommo::ParseSkills(R"pb(
    skills {
      id: 1
      name: "Slam"
      level: 1
      effect { cast_ms: 500 hit_ms: 200 reach: 3 damage: 5 all: true }
    }
  )pb");
  nanommo::World world(
      1, nanommo::Terrain(),
      nanommo::testing::With(nanommo::testing::Sword(), skills));
  world.Join(1, {.skills = {1}});
  nanommo::monsters::Kind kind = nanommo::testing::Skeleton();
  const uint32_t wild = world.Spawn(nanommo::MonsterOf(kind, 0.0f, 1.0f));
  kind.set_peaceful(true);
  const uint32_t tame = world.Spawn(nanommo::MonsterOf(kind, 1.0f, 0.0f));

  world.Pick(1, wild);
  EXPECT_EQ(world.players().at(1).target, wild);
  world.Pick(1, tame);
  EXPECT_EQ(world.players().at(1).target, 0u);
  world.UseSkill(1, 1);
  for (int tick = 0; tick < 12; ++tick) {
    world.Step(kTick);
  }

  EXPECT_LT(world.monsters().at(wild).health,
            world.monsters().at(wild).max_health);
  EXPECT_EQ(world.monsters().at(tame).health,
            world.monsters().at(tame).max_health);
}

TEST(Monsters, RunsAtPlayersItSeesThenSwings) {
  std::mt19937 random(7);
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  const nanommo::IdMap<nanommo::Player> players = {{1, {.x = 2.5f}}};

  const nanommo::Terrain board;
  nanommo::Hunt(monster, players, {1}, board, kTick, random);
  EXPECT_EQ(monster.prey, 1u);
  EXPECT_EQ(monster.motion, nanommo::Motion::kRun);

  for (int tick = 0; tick < 10; ++tick) {
    nanommo::Hunt(monster, players, {1}, board, kTick, random);
  }
  EXPECT_LE(2.5f - monster.x, monster.reach);
  EXPECT_GE(2.5f - monster.x,
            monster.reach * nanommo::World::kCloseIn - 0.001f);
  EXPECT_EQ(monster.motion, nanommo::Motion::kAttack);
}

TEST(Monsters, StopsWithItsPreyOutsideItsBody) {
  std::mt19937 random(7);
  nanommo::Monster large =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  large.reach = 2.6f;
  large.girth = 2.4f;
  const nanommo::IdMap<nanommo::Player> players = {{1, {.x = 2.9f}}};
  const nanommo::Terrain board;
  for (int tick = 0; tick < 20; ++tick) {
    nanommo::Hunt(large, players, {1}, board, kTick, random);
  }
  EXPECT_GE(2.9f - large.x, 2.4f - 0.011f);
  EXPECT_EQ(large.motion, nanommo::Motion::kAttack);
}

TEST(Monsters, RunsAndWalksAtItsKindsSpeeds) {
  std::mt19937 random(7);
  const nanommo::Monster skeleton =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  EXPECT_FLOAT_EQ(skeleton.walk_speed, nanommo::World::kWalkSpeed);
  EXPECT_FLOAT_EQ(skeleton.run_speed, nanommo::World::kRunSpeed);
  nanommo::monsters::Kind cat = nanommo::testing::Skeleton();
  cat.mutable_fight()->set_walk_speed(1.2f);
  cat.mutable_fight()->set_run_speed(6.0f);
  cat.mutable_fight()->set_sight(20.0f);
  cat.mutable_fight()->set_leash(30.0f);
  nanommo::Monster monster = nanommo::MonsterOf(cat, 0.0f, 0.0f);
  EXPECT_FLOAT_EQ(monster.walk_speed, 1.2f);

  const nanommo::IdMap<nanommo::Player> players = {{1, {.x = 15.0f}}};
  const nanommo::Terrain board;
  for (int tick = 0; tick < 10; ++tick) {
    nanommo::Hunt(monster, players, {1}, board, kTick, random);
  }
  EXPECT_EQ(monster.motion, nanommo::Motion::kRun);
  EXPECT_NEAR(monster.x.metres(), 3.0f, 0.01f);
}

TEST(Monsters, SpotsLivingPlayersInSightAndNearHome) {
  const nanommo::Terrain board;
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), -3.0f, 0.0f);
  monster.home_x = -3.0f;

  EXPECT_EQ(nanommo::Spot(monster, {{1, {.x = 0.5f}}}, {1}, board), 0u);
  EXPECT_EQ(nanommo::Spot(monster,
                          {{1, {.x = -1.0f, .motion = nanommo::Motion::kDead}}},
                          {1}, board),
            0u);
  monster.x = 0.0f;
  EXPECT_EQ(nanommo::Spot(monster, {{1, {.x = 1.5f}}}, {1}, board), 0u);
  EXPECT_EQ(nanommo::Spot(monster, {{1, {.x = -1.0f}}, {2, {.x = 0.5f}}},
                          {1, 2}, board),
            2u);
  EXPECT_EQ(nanommo::Spot(monster,
                          {{1, {.x = -1.0f}}, {2, {.x = 0.5f, .unseen = true}}},
                          {1, 2}, board),
            1u);
}

TEST(Monsters, SpotsOnlyThePlayersAroundIt) {
  const nanommo::Terrain board;
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  const nanommo::IdMap<nanommo::Player> players = {{1, {.x = 1.0f}},
                                                   {2, {.x = 2.0f}}};

  EXPECT_EQ(nanommo::Spot(monster, players, {1, 2}, board), 1u);
  EXPECT_EQ(nanommo::Spot(monster, players, {2}, board), 2u);
  EXPECT_EQ(nanommo::Spot(monster, players, {}, board), 0u);
  monster.threat[1] = 10;
  EXPECT_EQ(nanommo::Spot(monster, players, {}, board), 1u);
}

TEST(Monsters, GoesForWhoHurtItPastItsLeash) {
  const nanommo::Terrain board;
  std::mt19937 random(1);
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  monster.leash = 5.0f;
  monster.wander = 12.0f;
  monster.home_x = -12.0f;
  monster.motion = nanommo::Motion::kWalk;
  monster.target_x = -2.0f;
  nanommo::IdMap<nanommo::Player> players = {{1, {.x = 2.0f}}};

  EXPECT_EQ(nanommo::Spot(monster, players, {1}, board), 0u);
  monster.threat[1] = 10;
  EXPECT_EQ(nanommo::Spot(monster, players, {1}, board), 1u);
  nanommo::Hunt(monster, players, {1}, board, kTick, random);
  EXPECT_EQ(monster.motion, nanommo::Motion::kRun);
  EXPECT_GT(monster.x, 0.0f);

  players.at(1).x = 5.5f;
  EXPECT_EQ(nanommo::Spot(monster, players, {1}, board), 0u);
}

TEST(Monsters, StopsWalkingWhenHurtFromTooFarAway) {
  const nanommo::Terrain board;
  std::mt19937 random(1);
  nanommo::Monster monster =
      nanommo::MonsterOf(nanommo::testing::Skeleton(), 0.0f, 0.0f);
  monster.motion = nanommo::Motion::kWalk;
  monster.target_x = 3.0f;
  const nanommo::IdMap<nanommo::Player> players = {{1, {.x = 25.0f}}};

  nanommo::Hunt(monster, players, {1}, board, kTick, random);
  EXPECT_EQ(monster.motion, nanommo::Motion::kWalk);
  monster.threat[1] = 10;
  nanommo::Hunt(monster, players, {1}, board, kTick, random);
  EXPECT_EQ(monster.motion, nanommo::Motion::kIdle);
  EXPECT_GT(monster.rest.count(), 0);
}

TEST(Monsters, CampsAboveTheBeachAwayFromTheMiddle) {
  const nanommo::Terrain island(
      1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT)));

  const auto camps = nanommo::Camps(island, 8, {});

  EXPECT_EQ(camps.size(), 8u);
  for (const auto& [x, z] : camps) {
    EXPECT_GE(std::hypot(x, z), 30.0f);
    EXPECT_GE(island.Height(x, z), 1.0f);
  }
  EXPECT_EQ(nanommo::Camps(island, 8, {}), camps);
}

TEST(Monsters, KeepOffTheCrossing) {
  nanommo::IslandShape shape =
      nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT));
  const auto camp = nanommo::Camps(nanommo::Terrain(1, shape), 8, {}).front();
  shape.crossing = {.x = camp.first, .z = camp.second, .radius = 12.0f};
  const nanommo::Terrain island(1, shape);
  const auto camps = nanommo::Camps(island, 8, {});
  EXPECT_EQ(camps.size(), 8u);
  for (const auto& [x, z] : camps) {
    EXPECT_FALSE(island.AtCrossing(x, z));
  }

  const auto [x, z] = camp;
  nanommo::Position at{.x = x + 20.0f, .z = z};
  for (float out = 20.0f; out > 0.0f; out -= 0.1f) {
    nanommo::Prowl(island, at, x + out, z, 0.0f);
  }
  EXPECT_GT(std::hypot(at.x - x, at.z - z), 11.9f);
  nanommo::Position leaving{.x = x, .z = z};
  nanommo::Prowl(island, leaving, x + 0.1f, z, 0.0f);
  EXPECT_NE(leaving.x, x);
}

TEST(Monsters, CampsKeepOffThePoolsUnderFalls) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain meadows(1, nanommo::ShapeOf(world, 0));
  ASSERT_FALSE(meadows.basins().empty());

  const auto camps = nanommo::Camps(meadows, 127, {});

  ASSERT_GE(camps.size(), 100u);
  for (const nanommo::Basin& pool : meadows.basins()) {
    for (const auto& [x, z] : camps) {
      EXPECT_GE(std::hypot(x - pool.x, z - pool.z),
                pool.radius + nanommo::kHomeFromAPool);
    }
  }
}

TEST(Monsters, CampsSpreadOverTheLand) {
  const nanommo::Terrain island(
      1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT)));

  const auto camps = nanommo::Camps(island, 40, {});

  ASSERT_EQ(camps.size(), 40u);
  for (std::size_t i = 0; i < camps.size(); ++i) {
    for (std::size_t j = i + 1; j < camps.size(); ++j) {
      EXPECT_GE(std::hypot(camps[i].first - camps[j].first,
                           camps[i].second - camps[j].second),
                nanommo::kCampSpacing);
    }
  }
  for (const float x : {-1.0f, 1.0f}) {
    for (const float z : {-1.0f, 1.0f}) {
      EXPECT_TRUE(std::ranges::any_of(camps, [x, z](const auto& camp) {
        return camp.first * x > 0.0f && camp.second * z > 0.0f;
      }));
    }
  }
}

TEST(Monsters, CampsKeepAwayFromFixedHomes) {
  const nanommo::Terrain island(
      1, nanommo::PlainShape(*nanommo::ReadWorld(NANOMMO_CONTENT)));
  const auto [x, z] = nanommo::Camps(island, 8, {}).front();

  const auto camps = nanommo::Camps(island, 8, {{.x = x, .z = z}});

  ASSERT_EQ(camps.size(), 8u);
  for (const auto& camp : camps) {
    EXPECT_GE(std::hypot(camp.first - x, camp.second - z),
              nanommo::kCampSpacing);
  }
}

TEST(Monsters, TheHomesOfACampLieApart) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  std::set<uint32_t> in_camps;
  for (const nanommo::monsters::Camps& camps : content.monsters.camps) {
    in_camps.insert(camps.kind());
  }
  for (const int land : {0, 1}) {
    const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                   nanommo::ShapeOf(content.world, land));
    auto homes = nanommo::HomesIn(terrain, land, content);
    std::erase_if(homes, [&](const nanommo::Home& home) {
      return !in_camps.contains(home.kind) || home.at.storey != 0 ||
             terrain.FromMiddle(home.at.x.metres(), home.at.z.metres()) < 10.0f;
    });
    ASSERT_GT(homes.size(), 200u);
    for (std::size_t i = 0; i < homes.size(); ++i) {
      EXPECT_FALSE(
          terrain.Guarded(homes[i].at.x.metres(), homes[i].at.z.metres()));
      for (std::size_t j = i + 1; j < homes.size(); ++j) {
        EXPECT_GT(std::hypot(homes[i].at.x - homes[j].at.x,
                             homes[i].at.z - homes[j].at.z),
                  8.5f);
      }
    }
  }
}

TEST(Monsters, LeavePlayersAloneWhereQuestsSendThem) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  int places = 0;
  for (const uint32_t seed : {1u, 2u, 3u}) {
    for (const int land : {0, 1}) {
      const nanommo::Terrain terrain(seed + nanommo::Lands()[land].seed,
                                     nanommo::ShapeOf(content.world, land));
      const std::vector<nanommo::Home> homes =
          nanommo::HomesIn(terrain, land, content);
      for (const auto& [id, quest] : content.quests) {
        for (const nanommo::quests::Visit& visit : quest.visit()) {
          if (nanommo::LandNamed(visit.land()) != land) {
            continue;
          }
          ++places;
          for (const nanommo::Home& home : homes) {
            const auto& kind = content.monsters.kinds.at(home.kind);
            if (home.at.storey != 0 || kind.peaceful()) {
              continue;
            }
            EXPECT_GT(std::hypot(home.at.x.metres() - visit.x(),
                                 home.at.z.metres() - visit.z()),
                      kind.fight().sight() + kind.fight().wander())
                << kind.name() << " at " << visit.where() << ", seed " << seed;
          }
        }
      }
    }
  }
  EXPECT_GT(places, 30);
}

// In the shipped lands, on the seeds that the worlds of compose.yaml run.
TEST(Monsters, CampsKeepOffTheGatesOfTheTowns) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  int towns = 0;
  for (const uint32_t seed : {1u, 2u}) {
    for (int index = 0; index < std::ssize(nanommo::Lands()); ++index) {
      const nanommo::Terrain terrain(seed + nanommo::Lands()[index].seed,
                                     nanommo::ShapeOf(content.world, index));
      if (terrain.town() <= 0.0f) {
        continue;
      }
      ++towns;
      nanommo::World land(seed, terrain,
                          std::make_shared<const nanommo::Content>(content));
      nanommo::SpawnMonsters(land, index, content);
      ASSERT_GT(land.monsters().size(), 100u);
      std::mt19937 random(seed);
      for (const auto& [id, spawned] : land.monsters()) {
        nanommo::Monster monster = spawned;
        const float x = monster.home_x.metres();
        const float z = monster.home_z.metres();
        const float farthest_blow = nanommo::ChaseOf(monster) + monster.reach;
        EXPECT_GE(std::hypot(x, z) - terrain.TownEdge(x, z),
                  nanommo::kHomeFromTheWall);
        float nearest = std::numeric_limits<float>::infinity();
        for (int way = 0; way < 4; ++way) {
          const nanommo::Place gate = terrain.WayIn(way);
          nearest = std::min(nearest, std::hypot(gate.x - x, gate.z - z));
        }
        EXPECT_GE(nearest, nanommo::kHomeFromAGate) << x << ", " << z;
        EXPECT_GT(nearest, monster.wander + monster.sight);
        EXPECT_GT(nearest, farthest_blow);
        if (nearest > 2.0f * nanommo::kHomeFromAGate) {
          continue;
        }
        for (int tick = 0; tick < 20 * 120; ++tick) {
          nanommo::Wander(monster, {}, {}, terrain, kTick, random);
          for (int way = 0; way < 4; ++way) {
            const nanommo::Place gate = terrain.WayIn(way);
            ASSERT_GE(std::hypot(gate.x - monster.x.metres(),
                                 gate.z - monster.z.metres()),
                      nearest - monster.wander - 0.01f);
          }
        }
      }
    }
  }
  EXPECT_GE(towns, 2);
}

TEST(Monsters, CampsOfDifferentKindsStandApart) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  nanommo::World meadows(
      1, nanommo::Terrain(1, nanommo::PlainShape(content.world)),
      std::make_shared<const nanommo::Content>(content));
  nanommo::SpawnMonsters(meadows, 0, content);

  int stacked = 0;
  for (const auto& [a, first] : meadows.monsters()) {
    for (const auto& [b, second] : meadows.monsters()) {
      if (a < b && first.kind != second.kind && first.storey == second.storey &&
          std::hypot(first.x.metres() - second.x.metres(),
                     first.z.metres() - second.z.metres()) < 5.0f) {
        ++stacked;
      }
    }
  }
  EXPECT_GT(meadows.monsters().size(), 0u);
  EXPECT_EQ(stacked, 0);
}

TEST(Monsters, SwingsOnceItGetsThereFromAllRound) {
  const nanommo::Terrain board;
  int stuck = 0;
  for (int k = 0; k < 360; ++k) {
    std::mt19937 random(k);
    const float angle = static_cast<float>(k) * 0.0174533f;
    const float far = 1.5f + static_cast<float>(k % 7) * 0.21f;
    const float px = 1.234f + static_cast<float>(k % 5) * 0.1111f;
    const float pz = -0.777f + static_cast<float>(k % 3) * 0.3333f;
    nanommo::Monster monster = nanommo::MonsterOf(nanommo::testing::Skeleton(),
                                                  px + far * std::cos(angle),
                                                  pz + far * std::sin(angle));
    monster.home_x = monster.x;
    monster.home_z = monster.z;
    const nanommo::IdMap<nanommo::Player> players = {{1, {.x = px, .z = pz}}};
    for (int tick = 0; tick < 60; ++tick) {
      nanommo::Hunt(monster, players, {1}, board, kTick, random);
    }
    if (monster.motion != nanommo::Motion::kAttack) {
      ++stuck;
    }
  }
  EXPECT_EQ(stuck, 0);
}
