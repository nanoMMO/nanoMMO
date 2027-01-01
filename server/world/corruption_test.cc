#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/blight.h"
#include "common/terrain/terrain.h"
#include "server/net/shown.h"
#include "server/testing/test_content.h"
#include "server/world/blights.h"
#include "server/world/field.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
#include "server/world/world.h"

namespace {
constexpr std::chrono::milliseconds kTick(50);

void Pass(nanommo::World& world, std::chrono::milliseconds time) {
  for (auto left = time; left > std::chrono::milliseconds::zero();
       left -= kTick) {
    world.Step(kTick);
  }
}

std::shared_ptr<const nanommo::Content> Corrupted(float chance) {
  nanommo::monsters::Kind skeleton = nanommo::testing::Skeleton();
  skeleton.mutable_gold()->set_min(10);
  skeleton.mutable_gold()->set_max(10);
  nanommo::Content content = *nanommo::testing::With(
      nanommo::testing::Sword(), {}, {.kinds = {{1, skeleton}}});
  auto& creatures = *content.corruption.mutable_creatures();
  creatures.set_chance(chance);
  creatures.set_health(2.5f);
  creatures.set_damage(1.6f);
  creatures.set_reward(3.0f);
  return std::make_shared<const nanommo::Content>(std::move(content));
}

nanommo::Monster SkeletonAt(float x, float z) {
  return nanommo::MonsterOf(nanommo::testing::Skeleton(), x, z);
}

nanommo::corruption::Ground Sore() {
  return nanommo::ParseCorruption(R"pb(
           grounds {
             lands: "Meadows"
             most: 1
             radius { least: 3 most: 3 }
             rests_s { least: 1 most: 1 }
             rises_s: 2
             stays_s { least: 10 most: 10 }
             hurts: 0.1
             hurts_ms: 1000
           }
         )pb")
      ->grounds(0);
}

nanommo::Blights WithAPatch(float x, float z) {
  nanommo::Blights blights(Sore(), {}, {});
  std::mt19937 random(1);
  blights.Raise({.x = x, .z = z}, 3.0f, random);
  return blights;
}
}  // namespace

TEST(Corruption, MultipliesHealthDamageAndRewards) {
  std::vector<uint32_t> experience;
  std::vector<uint32_t> gold;
  for (const float chance : {0.0f, 1.0f}) {
    nanommo::World world(1, nanommo::Terrain(), Corrupted(chance));
    world.Join(1, {});
    const uint32_t id = world.Spawn(SkeletonAt(1.0f, 0.0f));
    const nanommo::Monster& skeleton = world.monsters().at(id);
    EXPECT_EQ(skeleton.corrupted, chance == 1.0f);
    EXPECT_EQ(skeleton.max_health, chance == 1.0f ? 125 : 50);
    EXPECT_EQ(skeleton.health, skeleton.max_health);
    EXPECT_EQ(nanommo::ToProtocol(id, skeleton).corrupted(), chance == 1.0f);

    const int whole = world.players().at(1).health;
    while (world.players().at(1).health == whole) {
      world.Step(kTick);
    }
    EXPECT_EQ(whole - world.players().at(1).health, chance == 1.0f ? 8 : 5);

    world.Shield(1);
    world.Pick(1, id);
    world.SetInput(1, 0.0f, 0.0f, false, true);
    while (world.monsters().at(id).motion != nanommo::Motion::kDead) {
      world.Step(kTick);
    }
    experience.push_back(world.players().at(1).experience);
    gold.push_back(0);
    for (const auto& [drop, left] : world.bags().drops().all()) {
      gold.back() += left.gold;
    }
  }
  EXPECT_EQ(experience, (std::vector<uint32_t>{50, 150}));
  EXPECT_EQ(gold, (std::vector<uint32_t>{10, 30}));
}

TEST(Corruption, StaysUntilDeathAndIsRolledAgain) {
  nanommo::World world(1, nanommo::Terrain(), Corrupted(0.5f));
  world.Join(1, {});
  world.Shield(1);
  nanommo::Monster weak = SkeletonAt(1.0f, 0.0f);
  weak.max_health = 10;
  weak.respawn_time = std::chrono::seconds(1);
  const uint32_t id = world.Spawn(weak);
  world.Pick(1, id);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  int corrupted = 0;
  int sound = 0;
  bool was = world.monsters().at(id).corrupted;
  bool died = false;
  for (int tick = 0; tick < 4000; ++tick) {
    world.Step(kTick);
    const nanommo::Monster& monster = world.monsters().at(id);
    if (monster.motion == nanommo::Motion::kDead) {
      EXPECT_EQ(monster.corrupted, was);
      died = true;
      continue;
    }
    if (died) {
      died = false;
      was = monster.corrupted;
      ++(was ? corrupted : sound);
      world.Pick(1, id);
    }
    EXPECT_EQ(monster.corrupted, was);
    EXPECT_EQ(monster.max_health, was ? 25 : 10);
  }
  EXPECT_GT(corrupted, 5);
  EXPECT_GT(sound, 5);
}

TEST(Corruption, LeavesBossesAndTheirAddsAlone) {
  nanommo::World world(1, nanommo::Terrain(), Corrupted(1.0f));
  nanommo::Monster boss = SkeletonAt(1.0f, 0.0f);
  boss.phases.emplace_back().set_health(100);
  nanommo::Monster add = SkeletonAt(2.0f, 0.0f);
  const uint32_t called_by = world.Spawn(boss);
  add.called_by = called_by;
  const uint32_t added = world.Spawn(add);
  const uint32_t common = world.Spawn(SkeletonAt(3.0f, 0.0f));

  EXPECT_FALSE(world.monsters().at(called_by).corrupted);
  EXPECT_FALSE(world.monsters().at(added).corrupted);
  EXPECT_TRUE(world.monsters().at(common).corrupted);
}

TEST(Corruption, LeavesPeacefulOnesAlone) {
  nanommo::World world(1, nanommo::Terrain(), Corrupted(1.0f));
  nanommo::Monster peaceful = SkeletonAt(1.0f, 0.0f);
  peaceful.peaceful = true;

  EXPECT_FALSE(world.monsters().at(world.Spawn(peaceful)).corrupted);
}

TEST(Corruption, LeavesTheFieldsBossesAlone) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.corruption.mutable_creatures()->set_chance(1.0f);
  nanommo::World field(1, nanommo::Terrain(),
                       std::make_shared<const nanommo::Content>(content));
  field.battlefield().Reset();
  int bosses = 0;
  field.battlefield().field()->units().view<const nanommo::Monster>().each(
      [&](const nanommo::Monster& boss) {
        EXPECT_FALSE(boss.corrupted);
        ++bosses;
      });
  EXPECT_GT(bosses, 0);
}

TEST(Corruption, TheGroundHurtsInsideAPatchAndNotOutside) {
  nanommo::World world(1, nanommo::Terrain(), Corrupted(0.0f));
  world.SetBlights(WithAPatch(0.0f, 0.0f));
  world.Join(1, {});
  world.Join(2, {.x = 4.5f});
  Pass(world, std::chrono::seconds(3));
  const int whole = nanommo::MaxHealthOf(world.players().at(2));
  EXPECT_LT(world.players().at(1).health, whole);
  EXPECT_EQ(world.players().at(2).health, whole);

  const int before = world.players().at(1).health;
  Pass(world, std::chrono::seconds(4));
  EXPECT_EQ(before - world.players().at(1).health,
            4 * static_cast<int>(std::lround(0.1f * whole)));

  ASSERT_TRUE(world.Teleport(1, {.x = -4.5f}).ok());
  const int left = world.players().at(1).health;
  Pass(world, std::chrono::seconds(3));
  EXPECT_EQ(world.players().at(1).health, left);
}

TEST(Corruption, TellsThoseItKills) {
  nanommo::World world(1, nanommo::Terrain(), Corrupted(0.0f));
  world.SetBlights(WithAPatch(0.0f, 0.0f));
  world.Join(1, {.health = 1});
  Pass(world, std::chrono::seconds(3));
  ASSERT_EQ(world.players().at(1).motion, nanommo::Motion::kDead);
  const std::vector<nanommo::Event> events = world.TakeEvents();
  const auto death = std::ranges::find(events, nanommo::Event::Kind::kDeath,
                                       &nanommo::Event::kind);
  ASSERT_NE(death, events.end());
  EXPECT_EQ(death->cause.english, "You were slain by the corruption.");
}

TEST(Corruption, TheGroundSparesWhoeverIsInTheAir) {
  nanommo::IslandShape shape;
  shape.jump = {.height = 1.15f,
                .rising = 16.0f,
                .falling = 21.6f,
                .let_go = 3.0f,
                .fastest_fall = 18.0f,
                .steering = 12.0f,
                .coasting = 3.0f,
                .early = 0.12f,
                .late = 0.1f};
  nanommo::World world(1, nanommo::Terrain(1, shape), Corrupted(0.0f));
  world.SetBlights(WithAPatch(0.0f, 0.0f));
  world.Join(1, {});
  world.Join(2, {.x = 1.0f});
  Pass(world, std::chrono::seconds(3));
  const int before = world.players().at(1).health;
  const int still = world.players().at(2).health;
  uint32_t jumps = 0;
  for (int tick = 0; tick < 100; ++tick) {
    if (tick % 16 == 0) {
      ++jumps;
    }
    world.SetInput(1, 0.0f, 0.0f, false, false, 0.0f, jumps, true);
    world.Step(kTick);
  }
  EXPECT_LE(before - world.players().at(1).health,
            (still - world.players().at(2).health) / 3);
  EXPECT_LT(world.players().at(2).health, still);
}

TEST(Corruption, APatchRisesStaysAndGoes) {
  nanommo::Blights blights = WithAPatch(0.0f, 0.0f);
  std::mt19937 random(1);
  const nanommo::Terrain board;
  std::vector<float> grown;
  while (!blights.patches().empty()) {
    blights.Step(std::chrono::milliseconds(500), board, random);
    if (!blights.patches().empty()) {
      grown.push_back(blights.patches()[0].grown);
    }
  }
  ASSERT_EQ(grown.size(), 27u);
  EXPECT_FLOAT_EQ(grown[0], 0.25f);
  EXPECT_FLOAT_EQ(grown[3], 1.0f);
  EXPECT_FLOAT_EQ(grown[23], 1.0f);
  EXPECT_FLOAT_EQ(grown[26], 0.25f);
}

TEST(Corruption, PatchesKeepTheirDistances) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  for (int land = 0; land < content.world.lands_size(); ++land) {
    const std::string& name = content.world.lands(land).name();
    const nanommo::corruption::Ground* ground =
        nanommo::GroundOf(content.corruption, name);
    if (ground == nullptr) {
      continue;
    }
    SCOPED_TRACE(name);
    const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                   nanommo::ShapeOf(content.world, land));
    nanommo::World world(1, terrain,
                         std::make_shared<const nanommo::Content>(content));
    nanommo::SpawnMonsters(world, land, content.monsters);
    nanommo::SpawnNpcs(world, land, content.npcs);
    nanommo::SetBlights(world, land, content);
    nanommo::Blights blights = world.blights().front();
    std::mt19937 random(7);
    std::vector<nanommo::Blighted> seen;
    uint32_t newest = 0;
    for (int second = 0; second < 40000 && seen.size() < 40; ++second) {
      blights.Step(std::chrono::seconds(1), terrain, random);
      EXPECT_LE(blights.patches().size(), ground->most());
      EXPECT_LE(
          std::ranges::count_if(blights.patches(), &nanommo::Blighted::fog), 1);
      for (const nanommo::Blighted& patch : blights.patches()) {
        if (patch.id > newest) {
          newest = patch.id;
          seen.push_back(patch);
        }
      }
    }
    ASSERT_GE(seen.size(), 20u);
    const nanommo::corruption::Distances& clear = ground->clear();
    for (const nanommo::Blighted& patch : seen) {
      SCOPED_TRACE(testing::Message() << patch.x << ", " << patch.z);
      const auto from = [&patch](float x, float z) {
        return std::hypot(patch.x - x, patch.z - z) - patch.radius;
      };
      float lowest = std::numeric_limits<float>::infinity();
      for (float x = -patch.radius; x <= patch.radius; x += 0.5f) {
        for (float z = -patch.radius; z <= patch.radius; z += 0.5f) {
          if (std::hypot(x, z) <= patch.radius) {
            lowest = std::min(lowest, terrain.Height(patch.x + x, patch.z + z));
          }
        }
      }
      EXPECT_GT(lowest, nanommo::Terrain::kSeaLevel);
      EXPECT_GE(from(0.0f, 0.0f), clear.spawns() - 0.1f);
      if (terrain.town() > 0.0f) {
        EXPECT_GE(from(0.0f, 0.0f),
                  terrain.TownEdge(patch.x, patch.z) + clear.town() - 0.1f);
      }
      if (const nanommo::Crossing& crossing = terrain.shape().crossing;
          crossing.radius > 0.0f) {
        EXPECT_GE(from(crossing.x, crossing.z),
                  crossing.radius + clear.town() - 0.1f);
      }
      for (const nanommo::Gate& gate : nanommo::Gates()) {
        if (gate.land == land) {
          EXPECT_GE(from(gate.place.x, gate.place.z), clear.gates() - 0.1f);
        }
      }
      for (const auto& [id, monster] : world.monsters()) {
        EXPECT_GE(from(monster.home_x.metres(), monster.home_z.metres()),
                  clear.spawns() - 0.1f);
      }
      for (const nanommo::Footprint& building : terrain.footprints()) {
        EXPECT_GE(from(building.x, building.z), clear.buildings());
      }
      for (const nanommo::Terminal& terminal : terrain.shape().terminals) {
        EXPECT_GE(from(terminal.x, terminal.z), clear.buildings());
      }
      for (const nanommo::world::Road& road :
           nanommo::LandOf(content.world, land).roads()) {
        for (const nanommo::world::Place& point : road.through()) {
          EXPECT_GE(from(point.x(), point.z()), clear.roads() - 0.1f);
        }
      }
    }
  }
}

TEST(Corruption, WalksRoundAPatch) {
  nanommo::World world(1, nanommo::Terrain(), Corrupted(0.0f));
  nanommo::Blights blights(Sore(), {}, {});
  std::mt19937 random(1);
  blights.Raise({}, 2.0f, random);
  world.SetBlights(std::move(blights));
  world.Join(1, {.x = -4.5f});
  world.WalkTo(1, {.x = 4.5f});
  float closest = 10.0f;
  for (int tick = 0; tick < 400; ++tick) {
    world.Step(kTick);
    const nanommo::Player& player = world.players().at(1);
    closest =
        std::min(closest, std::hypot(player.x.metres(), player.z.metres()));
  }
  EXPECT_NEAR(world.players().at(1).x.metres(), 4.5f, 0.1f);
  EXPECT_GE(closest, 1.9f);
}
