#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/continent.h"
#include "common/content/items.h"
#include "common/content/skills.h"
#include "common/content/world.h"
#include "common/protocol/places.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"
#include "common/terrain/tiles.h"
#include "server/net/interest.h"
#include "server/testing/test_content.h"
#include "server/world/monsters.h"
#include "server/world/npcs.h"
#include "server/world/walking.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

constexpr std::chrono::milliseconds kTick(50);
constexpr float kSeconds = 0.05f;
constexpr float kNorthSeam = -256.0f;
constexpr float kSouthSeam = 256.0f;

std::shared_ptr<const Content> Files() {
  static const std::shared_ptr<const Content> files =
      std::make_shared<const Content>(*ReadContent(NANOMMO_CONTENT));
  return files;
}

struct Row {
  Tiles tiles;
  std::shared_ptr<Paths> paths;
};

const Row& Joined(uint32_t seed, bool northern_sky = true) {
  static std::map<std::pair<uint32_t, bool>, Row> made;
  Row& lands = made[{seed, northern_sky}];
  if (lands.tiles == nullptr) {
    world::World world = Files()->world;
    if (!northern_sky) {
      world.mutable_lands(LandNamed("Candlemere"))->clear_ceiling();
    }
    lands.tiles = std::make_shared<const std::vector<Terrain>>(
        JoinedTerrainsOf(world, seed));
    lands.paths = std::make_shared<Paths>(
        WorldGround(std::span<const Terrain>(*lands.tiles)));
  }
  return lands;
}

/// A way over a seam, to the south for 1 and to the north for -1.
struct Crossing {
  float seam = 0.0f;
  float ahead = 0.0f;
};

constexpr Crossing kCrossings[] = {{kNorthSeam, 1.0f},
                                   {kNorthSeam, -1.0f},
                                   {kSouthSeam, 1.0f},
                                   {kSouthSeam, -1.0f}};

class SeamsTest : public ::testing::TestWithParam<uint32_t> {
 protected:
  explicit SeamsTest(std::shared_ptr<const Content> content = Files())
      : content_(std::move(content)) {
    Renew();
  }

  void Renew(bool northern_sky = true) {
    const Row& lands = Joined(GetParam(), northern_sky);
    world_.emplace(GetParam(), lands.tiles, content_, lands.paths);
  }

  const WorldGround& ground() const { return world_->ground(); }

  /// The road over a neck, `z` meters from a seam or closest to it.
  Place OnTheRoad(float seam, float z = 0.0f) const {
    const std::vector<Place>& road =
        ground().tiles()[1].shape().join.roads[seam < 0.0f ? 0 : 1].through;
    return {.x = std::ranges::min_element(
                     road, {},
                     [&](const Place& at) { return std::abs(at.z - seam - z); })
                     ->x,
            .z = seam + z};
  }

  void Join(uint32_t id, Place at) {
    world_->Join(id, {.name = "alice", .x = at.x, .z = at.z});
    ASSERT_LT(std::hypot(at.x - player(id).x, at.z - player(id).z), 0.1f);
  }

  void Mount(uint32_t id) {
    ASSERT_TRUE(world_->GiveItem(id, "Griffin", 1).ok());
    const Inventory& bag = player(id).inventory;
    uint32_t slot = 0;
    while (bag.At(InBag(slot)) == nullptr ||
           bag.At(InBag(slot))->item() != 54) {
      ASSERT_LT(++slot, 100u);
    }
    ASSERT_TRUE(
        world_->bags().Move(id, InBag(slot), Worn(items::SLOT_MOUNT), 0).ok());
    ASSERT_TRUE(world_->Ride(id).ok());
    // The presses count from the first input on.
    Fly(1, 0.0f, 0.0f, 0.0f);
  }

  const Player& player(uint32_t id = 1) const {
    return world_->players().at(id);
  }

  float LevelOf(uint32_t id = 1) const {
    const Position at = At(player(id));
    return ground().At(at).Level(at);
  }

  std::string LandOf(uint32_t id = 1) const {
    return Lands()[player(id).land].name;
  }

  void Fly(int ticks, float x, float z, float rise) {
    for (int tick = 0; tick < ticks; ++tick) {
      jumps_ += rise > 0.0f && !held_ ? 1 : 0;
      held_ = rise > 0.0f;
      world_->SetInput(1, x, z, true, false, rise, jumps_, held_);
      world_->Step(kTick);
    }
  }

  void ClimbTo(float level) {
    for (int tick = 0; tick < 1000 && LevelOf() < level; ++tick) {
      Fly(1, 0.0f, 0.0f, 1.0f);
    }
    ASSERT_GE(LevelOf(), level);
  }

  /// Along x, then along z.
  void FlyTo(Place to) {
    for (int tick = 0; tick < 1000; ++tick) {
      const float x = to.x - player().x.metres();
      const float z = to.z - player().z.metres();
      if (std::abs(x) > 0.5f) {
        Fly(1, std::copysign(1.0f, x), 0.0f, 0.0f);
      } else if (std::abs(z) > 0.5f) {
        Fly(1, 0.0f, std::copysign(1.0f, z), 0.0f);
      }
    }
    ASSERT_NEAR(player().x.metres(), to.x, 1.0f);
    ASSERT_NEAR(player().z.metres(), to.z, 1.0f);
  }

  std::shared_ptr<const Content> content_;
  std::optional<World> world_;
  uint32_t jumps_ = 0;
  bool held_ = false;
};

TEST_P(SeamsTest, AreWalkedAndRiddenOverWithoutAStop) {
  for (const auto& [seam, ahead] : kCrossings) {
    for (const bool rides : {false, true}) {
      SCOPED_TRACE(::testing::Message()
                   << seam << " " << ahead << (rides ? " rides" : ""));
      Join(1, OnTheRoad(seam, -10.0f * ahead));
      if (rides) {
        Mount(1);
      }
      const float speed = player().stats.pace.run;
      const int ticks = static_cast<int>(20.0f / speed / kSeconds);
      for (int tick = 0; tick < ticks; ++tick) {
        const Position before = At(player());
        world_->SetInput(1, 0.0f, ahead, true);
        world_->Step(kTick);
        const Position at = At(player());
        ASSERT_NEAR((at.z - before.z) * ahead, speed * kSeconds, 0.002f)
            << at.z;
        ASSERT_EQ(at.x, before.x);
        ASSERT_EQ(at.height, Coordinate());
        ASSERT_EQ(player().land, ground().At(at).shape().join.land);
      }
      EXPECT_GT((player().z.metres() - seam) * ahead, 9.0f);
      EXPECT_EQ(player().riding, rides);
      world_->Leave(1);
    }
  }
}

TEST_P(SeamsTest, AreSwumOverInTheNorth) {
  for (const float x : {-150.0f, 150.0f}) {
    for (const float ahead : {-1.0f, 1.0f}) {
      for (const float rise : {0.0f, -1.0f}) {
        SCOPED_TRACE(::testing::Message() << x << " " << ahead << " " << rise);
        Join(1, {.x = x, .z = kNorthSeam - 8.0f * ahead});
        for (int tick = 0; tick < 100; ++tick) {
          world_->SetInput(1, 0.0f, 0.0f, true, false, rise);
          world_->Step(kTick);
        }
        ASSERT_NEAR(player().z.metres(), kNorthSeam - 8.0f * ahead, 0.01f);
        ASSERT_EQ(player().height.metres() < -1.0f, rise < 0.0f);
        const float speed =
            SpeedAt(ground(), At(player()), true, player().stats.pace);
        while ((player().z.metres() - kNorthSeam) * ahead < 8.0f) {
          const Position before = At(player());
          const float level = LevelOf();
          world_->SetInput(1, 0.0f, ahead, true, false, rise);
          world_->Step(kTick);
          const Position at = At(player());
          ASSERT_NEAR((at.z - before.z) * ahead, speed * kSeconds, 0.002f)
              << at.z;
          ASSERT_NEAR(at.x.metres(), x, 0.01f);
          ASSERT_NEAR(LevelOf(), level, 0.15f) << at.z;
        }
        EXPECT_EQ(LandOf(), ahead > 0.0f ? "Meadows" : "Candlemere");
        world_->Leave(1);
      }
    }
  }
}

TEST_P(SeamsTest, AreJumpedAndDashedOverAsElsewhere) {
  for (const auto& [seam, ahead] : kCrossings) {
    for (const bool dashes : {false, true}) {
      SCOPED_TRACE(::testing::Message()
                   << seam << " " << ahead << (dashes ? " dashes" : ""));
      Join(1, OnTheRoad(seam, -0.7f * ahead));
      Join(2, OnTheRoad(seam, -9.0f * ahead));
      const float yaw = ahead > 0.0f ? 0.0f : std::numbers::pi_v<float>;
      const auto press = [&](uint32_t presses) {
        for (const uint32_t id : {1u, 2u}) {
          world_->SetInput(id, 0.0f, ahead, true, false, 0.0f,
                           dashes ? 0 : presses, !dashes && presses > 0,
                           dashes ? presses : 0, yaw);
        }
        world_->Step(kTick);
      };
      press(0);
      const float level = LevelOf(1);
      const float other = LevelOf(2);
      const float z = player(1).z.metres();
      const float other_z = player(2).z.metres();
      for (int tick = 0; tick < 8; ++tick) {
        press(1);
        EXPECT_NEAR(player(1).z - z, player(2).z - other_z, 0.02f) << tick;
        if (!dashes) {
          EXPECT_NEAR(LevelOf(1) - level, LevelOf(2) - other, 0.02f) << tick;
        }
      }
      EXPECT_GT((player(1).z.metres() - seam) * ahead, dashes ? 3.0f : 0.4f);
      EXPECT_EQ(world_->InTheAir(1), !dashes);
      world_->Leave(1);
      world_->Leave(2);
    }
  }
}

TEST_P(SeamsTest, AreFlownOver) {
  for (const auto& [seam, ahead] : kCrossings) {
    for (const float x : {OnTheRoad(seam).x, 100.0f}) {
      SCOPED_TRACE(::testing::Message() << seam << " " << x << " " << ahead);
      const std::string beyond = seam < 0.0f ? "Candlemere" : "Ashlands";
      const std::string from = seam * ahead > 0.0f ? "Meadows" : beyond;
      Join(1, OnTheRoad(seam, -20.0f * ahead));
      Mount(1);
      ClimbTo(35.0f);
      FlyTo({.x = x, .z = seam - 24.0f * ahead});
      Fly(30, 0.0f, ahead, 0.0f);
      EXPECT_EQ(LandOf(), from);
      while ((player().z.metres() - seam) * ahead < 30.0f) {
        const Position before = At(player());
        const float level = LevelOf();
        Fly(1, 0.0f, ahead, 0.0f);
        ASSERT_TRUE(player().air.wings);
        ASSERT_NEAR((player().z - before.z) * ahead, 9.0f * kSeconds, 0.05f)
            << player().z.metres();
        ASSERT_NEAR(LevelOf(), level, 0.2f) << player().z.metres();
      }
      EXPECT_NE(LandOf(), from);
      EXPECT_GT(LevelOf(), 25.0f);
      world_->Leave(1);
      jumps_ = 0;
      held_ = false;
    }
  }
}

TEST_P(SeamsTest, BringAFlyerDownBeforeTheLandWithoutASky) {
  Renew(false);
  const float settle = Files()->world.defaults().flight().settle();
  // A landing from 1 m over the water takes a few meters.
  const float land = kNorthSeam - 8.0f;
  for (const float x : {OnTheRoad(kNorthSeam).x, -120.0f, 120.0f}) {
    for (const float rise : {0.0f, 1.0f}) {
      SCOPED_TRACE(::testing::Message() << x << " " << rise);
      Join(1, OnTheRoad(kNorthSeam, 60.0f));
      Mount(1);
      ClimbTo(60.0f);
      FlyTo({.x = x, .z = kNorthSeam + 60.0f});
      const int health = player().health;
      int ticks = 0;
      while (player().air.wings && ticks < 1000) {
        const float level = LevelOf();
        Fly(1, 0.0f, -1.0f, rise);
        ++ticks;
        ASSERT_GT(LevelOf(), level - (settle + 0.5f) * kSeconds)
            << player().z.metres();
      }
      EXPECT_LT(player().z.metres(), kNorthSeam + kBlendBand / 2.0f);
      EXPECT_GT(player().z.metres(), land);
      EXPECT_EQ(player().health, health);
      EXPECT_LT(LevelOf(), 12.0f);
      const bool wet = ground().At(At(player())).Swims(At(player()));
      EXPECT_EQ(wet, std::abs(x) > 100.0f);
      Fly(1, 0.0f, 0.0f, 0.0f);
      EXPECT_EQ(player().riding, !wet);
      if (!wet) {
        for (int hop = 0; hop < 10; ++hop) {
          for (int tick = 0; tick < 30; ++tick) {
            Fly(1, 0.0f, -1.0f, 1.0f);
            ASSERT_TRUE(!player().air.wings || player().z.metres() > land)
                << player().z.metres();
          }
          Fly(1, 0.0f, -1.0f, 0.0f);
        }
        EXPECT_EQ(LandOf(), "Candlemere");
      }
      world_->Leave(1);
      jumps_ = 0;
      held_ = false;
    }
  }
}

TEST_P(SeamsTest, AreClosedByTheDykeOnFoot) {
  Paths& paths = *world_->paths();
  for (const float x : {-150.0f, -90.0f, 90.0f, 150.0f}) {
    for (const float ahead : {-1.0f, 1.0f}) {
      const Place from =
          paths.OpenBy({.x = x, .z = kSouthSeam - 14.0f * ahead});
      world_->Join(1, {.name = "alice", .x = from.x, .z = from.z});
      for (int tick = 0; tick < 300; ++tick) {
        world_->SetInput(1, 0.0f, ahead, true, false, 1.0f,
                         static_cast<uint32_t>(tick / 20), true);
        world_->Step(kTick);
        ASSERT_LT((player().z.metres() - kSouthSeam) * ahead, 0.0f) << x;
      }
      world_->Leave(1);
    }
  }
}

TEST_P(SeamsTest, AreCrossedOnTheWayFromLandToLand) {
  const Place middles[] = {{.z = -512.0f}, {}, {.z = 512.0f}};
  for (const auto& [from, to] :
       {std::pair(0, 1), std::pair(1, 0), std::pair(1, 2), std::pair(2, 1)}) {
    SCOPED_TRACE(::testing::Message() << from << " to " << to);
    Join(1, middles[from]);
    world_->WalkTo(1, PositionOf(middles[to]));
    int still = 0;
    for (int tick = 0; tick < 20 * 600 && still < 20; ++tick) {
      const Position before = At(player());
      world_->Step(kTick);
      still = At(player()) == before ? still + 1 : 0;
    }
    EXPECT_NEAR(player().x.metres(), middles[to].x, 0.1f);
    EXPECT_NEAR(player().z.metres(), middles[to].z, 0.1f);
    EXPECT_EQ(player().land, ground().tiles()[to].shape().join.land);
    world_->Leave(1);
  }
}

TEST_P(SeamsTest, KeepThePeopleOfEachLandWhereTheyAre) {
  std::map<uint32_t, int> kinds;
  std::set<uint32_t> patches;
  std::size_t townsfolk = 0;
  for (const Terrain& tile : ground().tiles()) {
    const int land = tile.shape().join.land;
    const std::size_t before = world_->monsters().size();
    SpawnMonsters(*world_, land, *Files());
    SpawnNpcs(*world_, land, Files()->npcs);
    LightFires(*world_, land, Files()->world);
    SetBlights(*world_, land, *Files());

    World alone(
        GetParam(),
        Terrain(GetParam() + Lands()[land].seed, ShapeOf(Files()->world, land)),
        Files());
    SpawnMonsters(alone, land, *Files());
    SpawnNpcs(alone, land, Files()->npcs);
    EXPECT_NEAR(static_cast<float>(world_->monsters().size() - before),
                static_cast<float>(alone.monsters().size()),
                0.1f * static_cast<float>(alone.monsters().size()))
        << Lands()[land].name;
    townsfolk += alone.townsfolk().all().size();
    for (const auto& [id, npc] : alone.townsfolk().all()) {
      const bool there = std::ranges::any_of(
          world_->townsfolk().all(), [&](const auto& entry) {
            const Npc& other = entry.second;
            return other.kind == npc.kind &&
                   std::hypot(other.x - npc.x,
                              other.z - npc.z - tile.middle().z) < 0.01f;
          });
      EXPECT_TRUE(there) << npc.name;
    }
  }
  EXPECT_EQ(world_->townsfolk().all().size(), townsfolk);
  for (const auto& [id, monster] : world_->monsters()) {
    const float x = monster.home_x.metres();
    const float z = monster.home_z.metres();
    EXPECT_GT(ground().At(x, z).FromNeckRoads(x, z), 20.0f) << x << ", " << z;
  }
  ASSERT_EQ(world_->blights().size(), 3u);
  for (int second = 0; second < 2000; ++second) {
    world_->Step(std::chrono::seconds(1));
  }
  std::size_t all = 0;
  for (std::size_t tile = 0; tile < 3; ++tile) {
    for (const Blighted& patch : world_->blights()[tile].patches()) {
      ++all;
      patches.insert(patch.id);
      EXPECT_EQ(ground().IndexAt(patch.x, patch.z), tile);
      EXPECT_GT(ground().At(patch.x, patch.z).FromNeckRoads(patch.x, patch.z),
                patch.radius);
    }
  }
  EXPECT_GT(all, 0u);
  EXPECT_EQ(patches.size(), all);
}

TEST_P(SeamsTest, LeaveThePlayerInTheLandOfTheDeath) {
  for (const float z :
       {kNorthSeam - 30.0f, kSouthSeam - 2.0f, kSouthSeam + 2.0f}) {
    const float seam = z < 0.0f ? kNorthSeam : kSouthSeam;
    Join(1, OnTheRoad(seam, z - seam));
    const std::string land = LandOf();
    Player dying = player();
    world_->Leave(1);
    dying.health = 1;
    world_->Join(1, dying);
    world_->AddFire(At(player()));
    world_->Step(kTick);
    ASSERT_EQ(player().motion, Motion::kDead);
    for (int tick = 0; tick < 20 * 20; ++tick) {
      world_->Step(kTick);
    }
    world_->Respawn(1);
    EXPECT_EQ(player().motion, Motion::kIdle);
    EXPECT_EQ(LandOf(), land);
    const Place middle = ground().At(At(player())).middle();
    EXPECT_NEAR(player().z.metres(), middle.z, 3.0f);
    world_->Leave(1);
  }
}

INSTANTIATE_TEST_SUITE_P(Seeds, SeamsTest, ::testing::Values(1u, 2u));

/// With the plain sword of the tests, two monsters and a skill around the
/// player.
class FightsAtSeamsTest : public SeamsTest {
 protected:
  FightsAtSeamsTest() : SeamsTest(testing::With(testing::Gear(), Nova())) {}

  static SkillTable Nova() {
    return *ParseSkills(R"pb(
      skills {
        id: 1
        name: "Nova"
        level: 1
        cooldown_ms: 100
        effect { cast_ms: 500 hit_ms: 200 reach: 4 damage: 10 all: true }
      }
    )pb");
  }

  static monsters::Kind Chaser() {
    monsters::Kind kind = testing::Skeleton();
    kind.mutable_fight()->set_sight(20.0f);
    kind.mutable_fight()->set_leash(40.0f);
    return kind;
  }

  uint32_t SpawnAt(const monsters::Kind& kind, Place at) {
    return world_->Spawn(MonsterOf(kind, at.x, at.z));
  }
};

TEST_P(FightsAtSeamsTest, AMonsterFollowsOverASeamAndGoesHomeAgain) {
  for (const auto& [seam, ahead] : kCrossings) {
    SCOPED_TRACE(::testing::Message() << seam << " " << ahead);
    Renew();
    const Place home = OnTheRoad(seam, -8.0f * ahead);
    const uint32_t id = SpawnAt(Chaser(), home);
    Join(1, OnTheRoad(seam, -2.0f * ahead));
    for (int tick = 0; tick < 400 && player().health == 100; ++tick) {
      const bool runs = (player().z.metres() - seam) * ahead < 7.0f;
      const Position before = At(world_->monsters().at(id));
      world_->SetInput(1, 0.0f, runs ? ahead : 0.0f, true);
      world_->Step(kTick);
      const Monster& monster = world_->monsters().at(id);
      if (runs && tick > 10) {
        EXPECT_GT((monster.z - before.z) * ahead, 0.1f) << before.z.metres();
      }
    }
    const Monster& monster = world_->monsters().at(id);
    EXPECT_LT(player().health, 100);
    EXPECT_GT((monster.z.metres() - seam) * ahead, 4.0f);
    world_->Leave(1);
    for (int tick = 0; tick < 60 * 20; ++tick) {
      world_->Step(kTick);
    }
    EXPECT_LT(
        std::hypot(monster.x.metres() - home.x, monster.z.metres() - home.z),
        4.0f);
  }
}

TEST_P(FightsAtSeamsTest, SwordsAndSkillsReachOverASeam) {
  for (const auto& [seam, ahead] : kCrossings) {
    for (const bool sword : {true, false}) {
      SCOPED_TRACE(::testing::Message() << seam << " " << ahead);
      Renew();
      monsters::Kind still = testing::Skeleton();
      still.mutable_fight()->set_wander(0.0f);
      const uint32_t far = SpawnAt(still, OnTheRoad(seam, 0.6f * ahead));
      const uint32_t near = SpawnAt(still, OnTheRoad(seam, -1.9f * ahead));
      Join(1, OnTheRoad(seam, -0.6f * ahead));
      if (sword) {
        world_->Pick(1, far);
        world_->SetInput(1, 0.0f, 0.0f, false, true);
      } else {
        ASSERT_TRUE(world_->Teach(1, "Nova").ok());
        world_->UseSkill(1, 1);
      }
      for (int tick = 0; tick < 25; ++tick) {
        world_->Step(kTick);
      }
      EXPECT_LT(world_->monsters().at(far).health, 50);
      EXPECT_EQ(world_->monsters().at(near).health < 50, !sword);
    }
  }
}

TEST_P(FightsAtSeamsTest, ADropIsPickedUpFromTheOtherSide) {
  for (const auto& [seam, ahead] : kCrossings) {
    Join(1, OnTheRoad(seam, -0.6f * ahead));
    Join(2, OnTheRoad(seam, 0.6f * ahead));
    const auto potions = [&] {
      uint32_t count = 0;
      for (uint32_t slot = 0; slot < 8; ++slot) {
        const items::Stack* stack = player(2).inventory.At(InBag(slot));
        count += stack != nullptr && stack->item() == 2 ? stack->count() : 0;
      }
      return count;
    };
    const uint32_t before = potions();
    ASSERT_TRUE(world_->bags().Drop(1, InBag(0)).ok());
    world_->bags().drops().Saved(1);
    EXPECT_TRUE(world_->bags().PickUpAll(2).ok());
    EXPECT_EQ(potions(), before + 3);
    world_->Leave(1);
    world_->Leave(2);
  }
}

TEST_P(FightsAtSeamsTest, PlayersSeeEachOtherOverASeam) {
  for (const auto& [seam, ahead] : kCrossings) {
    Join(1, OnTheRoad(seam, -20.0f * ahead));
    Join(2, OnTheRoad(seam, 20.0f * ahead));
    EXPECT_NE(player(1).land, player(2).land);
    Views views;
    views.Fill(world_->players(), world_->monsters(), {});
    const View& view = views.at(CellOf(player(1).x, player(1).z));
    EXPECT_TRUE(std::ranges::contains(view.players, 2u));
    world_->Leave(1);
    world_->Leave(2);
  }
}

INSTANTIATE_TEST_SUITE_P(Seeds, FightsAtSeamsTest, ::testing::Values(1u, 2u));

}  // namespace
}  // namespace nanommo
