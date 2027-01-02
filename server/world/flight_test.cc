#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/items.h"
#include "common/content/monsters.h"
#include "common/content/world.h"
#include "common/protocol/places.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"
#include "server/testing/test_content.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
#include "server/world/world.h"

namespace {

constexpr std::chrono::milliseconds kTick(50);
constexpr uint32_t kGriffin = 54;

nanommo::Terrain Plain(float town = 0.0f) {
  nanommo::IslandShape shape;
  shape.town.radius = town;
  shape.jump = {.height = 1.15f,
                .rising = 16.0f,
                .falling = 21.6f,
                .let_go = 3.0f,
                .fastest_fall = 18.0f,
                .steering = 12.0f,
                .coasting = 3.0f,
                .early = 0.12f,
                .late = 0.1f};
  shape.flight = {.ceiling = 90.0f,
                  .steering = 14.0f,
                  .coasting = 7.0f,
                  .lifting = 16.0f,
                  .clearance = 1.0f,
                  .lift = 12.0f,
                  .thins = 14.0f,
                  .over_town = 6.0f,
                  .town_slope = 20.0f,
                  .settle = 8.0f,
                  .rest = 20.0f};
  return nanommo::Terrain(1, shape);
}

std::shared_ptr<const nanommo::Content> Winged(float lasts = 0.0f) {
  auto content = std::make_shared<nanommo::Content>(
      *nanommo::testing::With(nanommo::testing::Sword()));
  nanommo::items::Item& griffin = content->items.by_id[54];
  griffin.set_id(54);
  griffin.set_name("Griffin");
  griffin.mutable_equip()->set_slot(nanommo::items::SLOT_MOUNT);
  nanommo::items::Mount& mount = *griffin.mutable_mount();
  mount.set_walk(1.8f);
  mount.set_run(5.4f);
  mount.mutable_wings()->set_ahead(9.0f);
  mount.mutable_wings()->set_climb(4.0f);
  mount.mutable_wings()->set_sink(6.0f);
  mount.mutable_wings()->set_lasts(lasts);
  return content;
}

nanommo::monsters::Kind Beast(float range, float low) {
  auto kinds = nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Beast"
      level: 1
      max_health: 100
      fight { damage: 5 reach: 2 swing_ms: 400 hit_ms: 200 sight: 20 leash: 20 }
      skills {
        id: 1
        name: "Shot"
        shape: CIRCLE
        size: 1
        telegraph_ms: 1000
        damage: 7
        cooldown_ms: 100000
        range: 1
      }
    }
  )pb");
  nanommo::monsters::Kind kind = kinds->kinds.at(1);
  kind.mutable_skills(0)->set_range(range);
  kind.mutable_skills(0)->set_size(range);
  kind.mutable_skills(0)->set_low(low);
  return kind;
}

class Rider {
 public:
  explicit Rider(const nanommo::Terrain& terrain, float x = 0.0f,
                 float lasts = 0.0f)
      : world_(1, terrain, Winged(lasts)) {
    world_.Join(1, {.name = "alice", .x = x});
    EXPECT_TRUE(world_.GiveItem(1, "Griffin", 1).ok());
    EXPECT_TRUE(world_.bags()
                    .Move(1, nanommo::InBag(0),
                          nanommo::Worn(nanommo::items::SLOT_MOUNT), 0)
                    .ok());
    EXPECT_TRUE(world_.Ride(1).ok());
    For(1, 0.0f, 0.0f);
  }

  void For(int ticks, float x, float rise) {
    for (int tick = 0; tick < ticks; ++tick) {
      if (rise > 0.0f && !held_) {
        ++jumps_;
      }
      held_ = rise > 0.0f;
      world_.SetInput(1, x, 0.0f, true, false, rise, jumps_, held_);
      world_.Step(kTick);
    }
  }

  void Climb(float height) {
    for (int tick = 0; tick < 1000 && this->height() < height; ++tick) {
      For(1, 0.0f, 1.0f);
    }
    ASSERT_GE(this->height(), height);
    For(10, 0.0f, 0.0f);
  }

  float height() const { return nanommo::At(player()).height.metres(); }
  const nanommo::Player& player() const { return world_.players().at(1); }
  nanommo::World& world() { return world_; }

 private:
  nanommo::World world_;
  uint32_t jumps_ = 0;
  bool held_ = false;
};

nanommo::Content OnTheIslandsAlone() {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  std::erase_if(content.monsters.spawns, [](const auto& spawn) {
    return spawn.land() != "Meadows" ||
           spawn.storey() != nanommo::SkyIslands::kStorey;
  });
  content.monsters.camps.clear();
  return content;
}

}  // namespace

TEST(Flight, StaysInTheSaddleUntilTheLanding) {
  Rider rider(Plain());
  rider.Climb(8.0f);
  EXPECT_TRUE(rider.player().air.wings);
  EXPECT_EQ(rider.world().Ride(1).message(), "You can't get off in the air.");
  EXPECT_TRUE(rider.player().riding);
  rider.For(60, 0.0f, -1.0f);
  EXPECT_EQ(rider.height(), 0.0f);
  EXPECT_FALSE(rider.player().air.wings);
  EXPECT_TRUE(rider.world().Ride(1).ok());
  EXPECT_FALSE(rider.player().riding);
}

TEST(Flight, EndsWithATeleport) {
  Rider rider(Plain());
  rider.Climb(8.0f);
  ASSERT_TRUE(rider.world().Teleport(1, {.x = 5.0f, .z = 3.0f}).ok());
  rider.For(1, 0.0f, 0.0f);
  EXPECT_EQ(rider.height(), 0.0f);
  EXPECT_FALSE(rider.player().air.wings);
  EXPECT_TRUE(rider.world().Ride(1).ok());
  EXPECT_FALSE(rider.player().riding);
}

TEST(Flight, EndsOnArrivalInAnotherLand) {
  Rider rider(Plain());
  rider.Climb(8.0f);
  ASSERT_TRUE(rider.player().air.wings);
  nanommo::World other(1, Plain(), Winged());
  other.Join(1, rider.player());
  EXPECT_FALSE(other.players().at(1).air.wings);
  EXPECT_TRUE(other.players().at(1).riding);
}

TEST(Flight, EndsWhenTheMountIsTiredWithTheRiderInTheSaddle) {
  Rider rider(Plain(), 0.0f, 4.0f);
  rider.world().TakeNotices();
  rider.For(70, 0.0f, 1.0f);
  EXPECT_TRUE(rider.player().air.wings);
  EXPECT_TRUE(rider.world().TakeNotices().empty());
  rider.For(130, 0.0f, 1.0f);
  EXPECT_FALSE(rider.player().air.wings);
  EXPECT_EQ(rider.height(), 0.0f);
  EXPECT_TRUE(rider.player().riding);
  const std::vector<nanommo::Notice> told = rider.world().TakeNotices();
  ASSERT_EQ(told.size(), 1u);
  EXPECT_EQ(told[0].text, "Your mount is tired and has to land.");
}

TEST(Flight, StaysTiredThroughATeleportAndANewLand) {
  Rider rider(Plain(), 0.0f, 10.0f);
  rider.For(120, 0.0f, 1.0f);
  const float tired = rider.player().air.tired;
  ASSERT_GT(tired, 0.4f);
  ASSERT_TRUE(rider.world().Teleport(1, {.x = 5.0f, .z = 3.0f}).ok());
  EXPECT_EQ(rider.player().air.tired, tired);
  ASSERT_TRUE(rider.world().Ride(1).ok());
  ASSERT_TRUE(rider.world().Ride(1).ok());
  EXPECT_EQ(rider.player().air.tired, tired);
  nanommo::World other(1, Plain(), Winged(10.0f));
  other.Join(1, rider.player());
  EXPECT_EQ(other.players().at(1).air.tired, tired);
}

TEST(Flight, LeavesTheHandsOnTheReins) {
  Rider rider(Plain());
  const uint32_t target =
      rider.world().Spawn(nanommo::MonsterOf(Beast(1.0f, 0.5f), 1.0f, 0.0f));
  rider.world().Pick(1, target);
  rider.Climb(6.0f);
  rider.world().SetInput(1, 0.0f, 0.0f, false, true);
  rider.world().UseSkill(1, 1);
  for (int tick = 0; tick < 5; ++tick) {
    rider.world().Step(kTick);
  }
  EXPECT_NE(rider.player().motion, nanommo::Motion::kSkill);
  EXPECT_TRUE(rider.player().riding);
}

TEST(Flight, IsOutOfReachOfMeleeButInRangeOfShots) {
  struct Case {
    float height;
    float range;
    float low;
    bool hurt;
  };
  for (const Case& test :
       {Case{1.0f, 1.0f, 0.5f, true}, Case{5.0f, 1.0f, 0.5f, false},
        Case{5.0f, 12.0f, 0.0f, true}, Case{5.0f, 12.0f, 0.5f, false},
        Case{20.0f, 12.0f, 0.0f, false}}) {
    Rider rider(Plain());
    rider.Climb(test.height);
    const int full = rider.player().health;
    rider.world().Spawn(
        nanommo::MonsterOf(Beast(test.range, test.low), 1.0f, 0.0f));
    int least = full;
    for (int tick = 0; tick < 40; ++tick) {
      rider.For(1, 0.0f, 0.0f);
      least = std::min(least, rider.player().health);
    }
    EXPECT_EQ(least < full, test.hurt)
        << test.height << " m up, range " << test.range << ", low " << test.low;
  }
}

TEST(Flight, EndsInAFallThatDoesntHurtAfterABlow) {
  Rider rider(Plain());
  rider.Climb(9.0f);
  const int full = rider.player().health;
  rider.world().Spawn(nanommo::MonsterOf(Beast(14.0f, 0.0f), 1.0f, 0.0f));
  for (int tick = 0; tick < 100 && rider.player().riding; ++tick) {
    rider.For(1, 0.0f, 0.0f);
  }
  ASSERT_FALSE(rider.player().riding);
  const int struck = rider.player().health;
  EXPECT_LT(struck, full);
  EXPECT_GT(rider.height(), 5.0f);
  EXPECT_EQ(rider.world().Ride(1).message(), "You can't get on in the air.");
  int fell = 0;
  while (rider.height() > 0.0f) {
    rider.For(1, 0.0f, 0.0f);
    ASSERT_LT(++fell, 40);
  }
  EXPECT_EQ(rider.player().health, struck);
}

TEST(Flight, SendsAMonsterHomeFromAnAttackerWhoFliesOff) {
  Rider rider(Plain());
  ASSERT_TRUE(rider.world().Ride(1).ok());
  nanommo::monsters::Kind slow = Beast(0.05f, 0.5f);
  slow.mutable_fight()->set_reach(0.05f);
  slow.mutable_fight()->set_run_speed(0.01f);
  const uint32_t id = rider.world().Spawn(nanommo::MonsterOf(slow, 1.5f, 0.0f));
  const auto beast = [&]() -> const nanommo::Monster& {
    return rider.world().monsters().at(id);
  };
  rider.world().Pick(1, id);
  for (int tick = 0; tick < 100 && beast().threat.empty(); ++tick) {
    rider.world().SetInput(1, 0.0f, 0.0f, false, true);
    rider.world().Step(kTick);
  }
  const int left = beast().health;
  ASSERT_LT(left, 100);
  rider.For(60, 0.0f, 0.0f);
  ASSERT_EQ(rider.player().motion, nanommo::Motion::kIdle);
  ASSERT_TRUE(rider.world().Ride(1).ok());
  rider.For(5, 0.0f, 0.0f);
  EXPECT_FALSE(beast().threat.empty());
  rider.Climb(6.0f);
  EXPECT_TRUE(beast().threat.empty());
  EXPECT_EQ(beast().health, 100);
}

TEST(Flight, GoesOnOverATownWhereRidingEndsOnTheGround) {
  Rider rider(Plain(30.0f), 70.0f);
  rider.Climb(2.0f);
  const nanommo::Terrain plain = Plain(30.0f);
  bool over = false;
  for (int tick = 0; tick < 600; ++tick) {
    const float x = nanommo::At(rider.player()).x.metres();
    rider.For(1, -1.0f, x > 50.0f ? 0.0f : -1.0f);
    const nanommo::Position at = nanommo::At(rider.player());
    ASSERT_TRUE(rider.player().riding) << at.x.metres();
    if (plain.InTown(at.x.metres(), at.z.metres())) {
      over = true;
      ASSERT_TRUE(rider.player().air.wings) << at.x.metres();
    }
  }
  EXPECT_TRUE(over);
}

TEST(Flight, TakesWhoBuysAGriffinUpToAFloatingIsland) {
  const auto content = std::make_shared<const nanommo::Content>(
      *nanommo::ReadContent(NANOMMO_CONTENT));
  const int land = nanommo::LandNamed("Meadows");
  const nanommo::IslandShape shape = nanommo::ShapeOf(content->world, land);
  const nanommo::Terrain meadows(1 + nanommo::Lands()[land].seed, shape);
  nanommo::World world(1, meadows, content);
  nanommo::SpawnNpcs(world, land, content->npcs);
  const auto merchant = std::ranges::find_if(
      world.townsfolk().all(),
      [](const auto& entry) { return entry.second.sells.contains(kGriffin); });
  ASSERT_NE(merchant, world.townsfolk().all().end());
  const nanommo::Position shop = nanommo::At(merchant->second);
  world.Join(1, {.name = "alice", .x = shop.x, .z = shop.z});
  ASSERT_TRUE(world.GiveGold(1, 2399).ok());
  EXPECT_FALSE(world.townsfolk().Buy(1, merchant->first, kGriffin).ok());
  ASSERT_TRUE(world.GiveGold(1, 1).ok());
  ASSERT_TRUE(world.townsfolk().Buy(1, merchant->first, kGriffin).ok());
  bool worn = false;
  for (uint32_t slot = 0; !worn && slot < 20; ++slot) {
    worn = world.bags()
               .Move(1, nanommo::InBag(slot),
                     nanommo::Worn(nanommo::items::SLOT_MOUNT), 0)
               .ok();
  }
  ASSERT_TRUE(worn);
  EXPECT_EQ(world.Ride(1).message(), "You can't ride here.");

  const nanommo::SkyIsland& island = shape.sky_islands.front();
  nanommo::Player outside = world.players().at(1);
  outside.x = island.x + 50.0f;
  outside.z = island.z;
  world.Join(1, outside);
  ASSERT_TRUE(world.Ride(1).ok());
  const auto at = [&world] { return nanommo::At(world.players().at(1)); };
  uint32_t jumps = 0;
  const auto fly = [&](int ticks, float x, float rise, const auto& until) {
    for (int tick = 0; tick < ticks && !until(); ++tick) {
      world.SetInput(1, x, 0.0f, true, false, rise, jumps, rise > 0.0f);
      world.Step(kTick);
    }
  };
  fly(1, 0.0f, 0.0f, [] { return false; });
  ++jumps;
  fly(600, 0.0f, 1.0f,
      [&] { return meadows.Level(at()) > island.height + 6.0f; });
  fly(200, -1.0f, 0.0f, [&] { return at().x.metres() < island.x + 1.0f; });
  fly(200, 0.0f, -1.0f, [&] { return !world.players().at(1).air.wings; });
  EXPECT_EQ(at().storey, nanommo::SkyIslands::kStorey);
  EXPECT_EQ(at().height, nanommo::Coordinate());
  EXPECT_TRUE(world.players().at(1).riding);
}

TEST(Flight, IsClosedToDuelists) {
  Rider rider(Plain());
  rider.world().Join(2, {.name = "bob", .x = 2.0f});
  rider.Climb(1.5f);
  ASSERT_TRUE(rider.world().dueling().Ask(2, "alice").ok());
  EXPECT_TRUE(rider.player().riding);
  ASSERT_TRUE(rider.world().dueling().Answer(1, true).ok());
  EXPECT_FALSE(rider.player().riding);
  rider.For(40, 0.0f, 0.0f);
  ASSERT_EQ(rider.height(), 0.0f);
  EXPECT_EQ(rider.world().Ride(1).message(),
            "You can't get on in a fight with another player.");
  ASSERT_TRUE(rider.world().dueling().GiveUp(1).ok());
  EXPECT_TRUE(rider.world().Ride(1).ok());
}

TEST(Flight, IsClosedForAWhileAfterABlowFromAPlayer) {
  Rider rider(Plain());
  ASSERT_TRUE(rider.world().Ride(1).ok());
  rider.world().Join(2, {.name = "bob", .x = 1.0f});
  ASSERT_TRUE(rider.world().dueling().Ask(2, "alice").ok());
  ASSERT_TRUE(rider.world().dueling().Answer(1, true).ok());
  rider.For(70, 0.0f, 0.0f);
  const int full = rider.player().health;
  rider.world().Pick(2, 0, 1);
  for (int tick = 0; tick < 60 && rider.player().health == full; ++tick) {
    rider.world().SetInput(2, 0.0f, 0.0f, false, true);
    rider.For(1, 0.0f, 0.0f);
  }
  rider.world().SetInput(2, 0.0f, 0.0f, false, false);
  ASSERT_LT(rider.player().health, full);
  ASSERT_TRUE(rider.world().dueling().GiveUp(1).ok());
  EXPECT_EQ(rider.world().Ride(1).message(),
            "You can't get on in a fight with another player.");
  EXPECT_GT(rider.world().players().at(2).no_mount.count(), 0);
  rider.For(190, 0.0f, 0.0f);
  EXPECT_FALSE(rider.world().Ride(1).ok());
  rider.For(30, 0.0f, 0.0f);
  EXPECT_TRUE(rider.world().Ride(1).ok());
}

TEST(SkyMonsters, WanderOnTheirIslands) {
  const auto content =
      std::make_shared<const nanommo::Content>(OnTheIslandsAlone());
  const int land = nanommo::LandNamed("Meadows");
  const nanommo::Terrain meadows(1 + nanommo::Lands()[land].seed,
                                 nanommo::ShapeOf(content->world, land));
  nanommo::World world(1, meadows, content);
  nanommo::SpawnMonsters(world, land, *content);
  EXPECT_GE(world.monsters().size(), 10u);
  std::map<uint32_t, int> homes;
  for (const auto& [id, monster] : world.monsters()) {
    homes[id] = meadows.sky()->At(monster.x.metres(), monster.z.metres());
    EXPECT_GE(homes[id], 0) << id;
    EXPECT_TRUE(meadows.Walkable(nanommo::At(monster))) << id;
  }
  float farthest = 0.0f;
  for (int tick = 0; tick < 3000; ++tick) {
    world.Step(kTick);
    for (const auto& [id, monster] : world.monsters()) {
      ASSERT_EQ(monster.storey, nanommo::SkyIslands::kStorey) << id;
      ASSERT_EQ(meadows.sky()->At(monster.x.metres(), monster.z.metres()),
                homes[id])
          << id;
      farthest = std::max(farthest, std::hypot(monster.x - monster.home_x,
                                               monster.z - monster.home_z));
    }
  }
  EXPECT_GT(farthest, 4.0f);
}

TEST(SkyMonsters, GoHomeWhenTheirAttackerJumpsOffTheIsland) {
  const auto content =
      std::make_shared<const nanommo::Content>(OnTheIslandsAlone());
  const int land = nanommo::LandNamed("Meadows");
  const nanommo::Terrain meadows(1 + nanommo::Lands()[land].seed,
                                 nanommo::ShapeOf(content->world, land));
  nanommo::World world(1, meadows, content);
  nanommo::SpawnMonsters(world, land, *content);
  uint32_t id = 0;
  float to_edge = 1000.0f;
  float x = 0.0f;
  float z = 0.0f;
  for (const auto& [unit, monster] : world.monsters()) {
    if (content->monsters.kinds.at(monster.kind).name() != "Wild Griffin") {
      continue;
    }
    for (int turn = 0; turn < 16; ++turn) {
      const float angle =
          static_cast<float>(turn) * std::numbers::pi_v<float> / 8.0f;
      float out = 0.0f;
      while (meadows.sky()->At(
                 monster.home_x.metres() + std::sin(angle) * out,
                 monster.home_z.metres() + std::cos(angle) * out) >= 0) {
        out += 0.5f;
      }
      if (out < to_edge) {
        id = unit;
        to_edge = out;
        x = std::sin(angle);
        z = std::cos(angle);
      }
    }
  }
  ASSERT_NE(id, 0u);
  const nanommo::Position home = nanommo::At(world.monsters().at(id));
  world.Join(1, {.name = "alice",
                 .x = home.x + x * 2.0f,
                 .z = home.z + z * 2.0f,
                 .storey = nanommo::SkyIslands::kStorey,
                 .health = 5000});
  ASSERT_EQ(world.players().at(1).storey, nanommo::SkyIslands::kStorey);
  world.Pick(1, id);
  world.SetInput(1, 0.0f, 0.0f, false, true);
  for (int tick = 0; tick < 100; ++tick) {
    world.Step(kTick);
  }
  ASSERT_LT(world.players().at(1).health, 5000);
  ASSERT_FALSE(world.monsters().at(id).threat.empty());
  world.SetInput(1, x, z, true);
  for (int tick = 0; tick < 300 && world.players().at(1).storey != 0; ++tick) {
    world.Step(kTick);
  }
  ASSERT_EQ(world.players().at(1).storey, 0);
  world.SetInput(1, 0.0f, 0.0f, false);
  for (int tick = 0; tick < 300; ++tick) {
    world.Step(kTick);
    ASSERT_EQ(world.monsters().at(id).storey, nanommo::SkyIslands::kStorey);
  }
  const nanommo::Player& player = world.players().at(1);
  const nanommo::Monster& griffin = world.monsters().at(id);
  EXPECT_LT(std::hypot(player.x - home.x, player.z - home.z),
            nanommo::ChaseOf(griffin));
  EXPECT_TRUE(griffin.threat.empty());
  EXPECT_EQ(griffin.health, griffin.max_health);
}
