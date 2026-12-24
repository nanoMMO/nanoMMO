#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "absl/status/status.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/items.h"
#include "common/content/recipes.h"
#include "common/terrain/terrain.h"
#include "server/world/inventory.h"
#include "server/world/world.h"

namespace {
constexpr std::chrono::milliseconds kTick(50);

constexpr uint32_t kRod = 17;
constexpr uint32_t kMinnow = 18;

std::shared_ptr<const nanommo::Content> Tackle() {
  return std::make_shared<const nanommo::Content>(
      nanommo::Content{.items = *nanommo::ParseItems(R"pb(
                         items {
                           id: 17
                           name: "Rod"
                           equip { slot: SLOT_MAIN_HAND }
                           rod { reach: 12 }
                         }
                         items { id: 18 name: "Minnow" stack: 20 }
                       )pb")});
}

nanommo::items::Stack Of(uint32_t item) {
  nanommo::items::Stack stack;
  stack.set_item(item);
  stack.set_count(1);
  return stack;
}

nanommo::Terrain Island() {
  return nanommo::Terrain(1, nanommo::IslandShape{});
}

float Shore(const nanommo::Terrain& terrain) {
  float x = 0.0f;
  while (x < terrain.edge() &&
         terrain.Height(x, 0.0f) >= nanommo::Terrain::kSeaLevel) {
    x += 0.5f;
  }
  return x;
}

nanommo::Player Angler(const nanommo::Terrain& terrain, bool rod) {
  nanommo::Player player{.name = "alice", .x = Shore(terrain) - 3.0f};
  if (rod) {
    player.inventory.Add(Tackle()->items, Of(kRod));
  }
  return player;
}

uint32_t Minnows(const nanommo::Player& player) {
  uint32_t minnows = 0;
  for (const auto& [slot, stack] : player.inventory.items().bag()) {
    if (stack.item() == kMinnow) {
      minnows += nanommo::CountOf(stack);
    }
  }
  return minnows;
}

void WaitForABite(nanommo::World& world, uint32_t id) {
  for (int tick = 0; tick < 400; ++tick) {
    const nanommo::Player& player = world.players().at(id);
    if (player.fishing && player.fished >= player.bite) {
      return;
    }
    world.Step(kTick);
  }
  FAIL() << "no fish bit in 20 s";
}

}  // namespace

TEST(Fishing, ARodCastsIntoTheWaterWithinItsReach) {
  const nanommo::Terrain terrain = Island();
  const float shore = Shore(terrain);
  ASSERT_LT(terrain.Height(shore + 4.0f, 0.0f), nanommo::Terrain::kSeaLevel);
  nanommo::World world(1, terrain, Tackle());
  world.Join(1, Angler(terrain, false));
  world.Join(2, Angler(terrain, true));

  EXPECT_EQ(world.professions().Cast(1, {.x = shore + 4.0f}).code(),
            absl::StatusCode::kFailedPrecondition);
  EXPECT_EQ(world.professions().Cast(2, {.x = shore - 10.0f}).code(),
            absl::StatusCode::kInvalidArgument);
  EXPECT_EQ(world.professions().Cast(2, {.x = shore + 20.0f}).code(),
            absl::StatusCode::kOutOfRange);
  EXPECT_FALSE(world.players().at(2).fishing);

  ASSERT_TRUE(world.professions().Cast(2, {.x = shore + 4.0f}).ok());
  ASSERT_TRUE(world.players().at(2).fishing);
  EXPECT_EQ(world.players().at(2).fishing->x, shore + 4.0f);
  EXPECT_GE(world.players().at(2).bite, nanommo::Professions::kSoonestBite);
  EXPECT_LE(world.players().at(2).bite, nanommo::Professions::kLatestBite);
  EXPECT_EQ(world.professions().Cast(2, {.x = shore + 4.0f}).code(),
            absl::StatusCode::kAlreadyExists);
}

TEST(Fishing, ReelsInAMinnowAfterABiteForExperienceInFishing) {
  const nanommo::Terrain terrain = Island();
  nanommo::World world(1, terrain, Tackle());
  world.Join(1, Angler(terrain, true));

  ASSERT_TRUE(world.professions().Cast(1, {.x = Shore(terrain) + 4.0f}).ok());
  WaitForABite(world, 1);
  ASSERT_TRUE(world.professions().Reel(1).ok());

  const nanommo::Player& player = world.players().at(1);
  EXPECT_FALSE(player.fishing);
  EXPECT_EQ(Minnows(player), 1u);
  EXPECT_EQ(player.professions.at(nanommo::recipes::FISHING), 20u);
}

TEST(Fishing, LosesTheFishReeledInTooSoonOrTooLate) {
  const nanommo::Terrain terrain = Island();
  nanommo::World world(1, terrain, Tackle());
  world.Join(1, Angler(terrain, true));
  const float water = Shore(terrain) + 4.0f;

  ASSERT_TRUE(world.professions().Cast(1, {.x = water}).ok());
  EXPECT_EQ(world.professions().Reel(1).code(),
            absl::StatusCode::kFailedPrecondition);
  EXPECT_FALSE(world.players().at(1).fishing);
  EXPECT_EQ(world.professions().Reel(1).code(),
            absl::StatusCode::kFailedPrecondition);

  ASSERT_TRUE(world.professions().Cast(1, {.x = water}).ok());
  WaitForABite(world, 1);
  for (auto run = std::chrono::nanoseconds::zero();
       run <= nanommo::Professions::kReelTime; run += kTick) {
    world.Step(kTick);
  }
  EXPECT_FALSE(world.players().at(1).fishing);
  EXPECT_EQ(Minnows(world.players().at(1)), 0u);
  EXPECT_FALSE(
      world.players().at(1).professions.contains(nanommo::recipes::FISHING));
}

TEST(Fishing, ARodReachesAsFarAsTheLongestCarried) {
  const nanommo::ItemTable items = *nanommo::ParseItems(R"pb(
    items {
      id: 1
      name: "Rod"
      equip { slot: SLOT_MAIN_HAND }
      rod { reach: 12 }
    }
    items {
      id: 2
      name: "Long Rod"
      equip { slot: SLOT_MAIN_HAND }
      rod { reach: 20 }
    }
    items { id: 3 name: "Bone" stack: 50 }
  )pb");
  nanommo::Inventory bag;
  bag.Add(items, Of(3));
  EXPECT_EQ(nanommo::RodReach(items, bag.items()), 0.0f);
  bag.Add(items, Of(1));
  EXPECT_EQ(nanommo::RodReach(items, bag.items()), 12.0f);
  bag.Add(items, Of(2));
  EXPECT_EQ(nanommo::RodReach(items, bag.items()), 20.0f);
}
