#include "server/world/strolls.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <numbers>
#include <random>
#include <vector>

#include <gtest/gtest.h>
#include "absl/status/statusor.h"

#include "common/content/content.h"
#include "common/terrain/lands.h"
#include "server/world/npcs.h"
#include "server/world/world.h"

namespace {

using std::chrono::milliseconds;

constexpr milliseconds kTick{50};

nanommo::Npc Guard() {
  return {
      .name = "Guard",
      .kind = 1,
      .pace = 1.0f,
      .round = {{.at = {.x = 2.0f}, .rest = milliseconds(1000), .yaw = 1.0f},
                {.at = {.x = 2.0f, .z = 1.0f}},
                {.at = {}, .rest = milliseconds(1000), .yaw = 0.0f}}};
}

void Pass(nanommo::Npc& npc, milliseconds time,
          const nanommo::Player* with = nullptr) {
  static std::mt19937 random(1);
  for (milliseconds at{0}; at < time; at += kTick) {
    nanommo::Stroll(npc, with, kTick, random);
  }
}

float Wrapped(float yaw) {
  return std::remainder(yaw, 2.0f * std::numbers::pi_v<float>);
}

}  // namespace

TEST(Stroll, WalksItsRoundAndRestsAtTheStops) {
  nanommo::Npc npc = Guard();
  Pass(npc, milliseconds(1000));
  EXPECT_TRUE(npc.walks);
  EXPECT_NEAR(npc.x.metres(), 1.0f, 0.06f);
  EXPECT_FLOAT_EQ(npc.yaw, std::numbers::pi_v<float> / 2.0f);
  Pass(npc, milliseconds(1100));
  EXPECT_FALSE(npc.walks);
  EXPECT_FLOAT_EQ(npc.x.metres(), 2.0f);
  EXPECT_FLOAT_EQ(npc.yaw, 1.0f);
  Pass(npc, milliseconds(1500));
  EXPECT_TRUE(npc.walks);
  Pass(npc, milliseconds(6000));
  EXPECT_LT(std::hypot(npc.x.metres(), npc.z.metres()), 2.3f);
}

TEST(Stroll, StaysAndTurnsToAPlayerForAWhile) {
  nanommo::Npc npc = Guard();
  Pass(npc, milliseconds(500));
  const float stood = npc.x.metres();
  nanommo::Player player;
  player.x = npc.x;
  player.z = -2.0f;
  npc.with = 7;
  npc.stays = milliseconds(1000);
  Pass(npc, milliseconds(900), &player);
  EXPECT_FALSE(npc.walks);
  EXPECT_EQ(npc.heeds, 7u);
  EXPECT_FLOAT_EQ(npc.x.metres(), stood);
  EXPECT_NEAR(std::abs(Wrapped(npc.yaw)), std::numbers::pi_v<float>, 0.01f);
  Pass(npc, milliseconds(500), &player);
  EXPECT_TRUE(npc.walks);
  EXPECT_EQ(npc.heeds, 0u);
  EXPECT_GT(npc.x.metres(), stood);
}

TEST(Stroll, LetsAPlayerGoWhoWalksAway) {
  nanommo::Npc npc = Guard();
  nanommo::Player player;
  player.z = 3.0f;
  npc.with = 7;
  npc.stays = milliseconds(9000);
  Pass(npc, milliseconds(500), &player);
  EXPECT_FALSE(npc.walks);
  player.z = 9.0f;
  Pass(npc, kTick, &player);
  EXPECT_TRUE(npc.walks);
}

TEST(Stroll, HasNewsAtATurnOrAStopAlone) {
  nanommo::Npc npc = Guard();
  std::mt19937 random(1);
  int news = 0;
  for (int tick = 0; tick < 100; ++tick) {
    nanommo::Stroll(npc, nullptr, kTick, random);
    news += npc.news ? 1 : 0;
  }
  EXPECT_GE(news, 3);
  EXPECT_LE(news, 6);
}

TEST(RoundOf, ReachesTheStopsOfTheGamesRoutes) {
  const absl::StatusOr<nanommo::Content> content =
      nanommo::ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok()) << content.status();
  int routes = 0;
  for (int land = 0; land < content->world.lands_size(); ++land) {
    for (const uint32_t seed : {1u, 2u, 3u, 11u, 42u}) {
      std::unique_ptr<nanommo::Terrain> terrain;
      std::unique_ptr<nanommo::Paths> paths;
      for (const nanommo::npcs::Spawn& spawn : content->npcs.spawns) {
        if (nanommo::LandNamed(spawn.land()) != land || !spawn.has_route()) {
          continue;
        }
        if (terrain == nullptr) {
          terrain = std::make_unique<nanommo::Terrain>(
              seed + nanommo::Lands()[land].seed,
              nanommo::ShapeOf(content->world, land));
          paths = std::make_unique<nanommo::Paths>(*terrain);
        }
        const absl::StatusOr<std::vector<nanommo::Corner>> round =
            nanommo::RoundOf(spawn, *terrain, *paths);
        ASSERT_TRUE(round.ok()) << spawn.land() << " kind " << spawn.kind()
                                << ": " << round.status();
        EXPECT_GT(std::ssize(*round), spawn.route().stops_size());
        for (const nanommo::Corner& corner : *round) {
          EXPECT_TRUE(terrain->Walkable(corner.at))
              << spawn.land() << " kind " << spawn.kind() << " at "
              << corner.at.x << ", " << corner.at.z;
        }
        ++routes;
      }
    }
  }
  EXPECT_GE(routes, 15);
}
