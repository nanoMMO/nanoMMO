#include "client/scenery/flocks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "client/scenery/survey.h"
#include "client/scenery/undergrowth.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

constexpr float kFrame = 1.0f / 30.0f;

const nanommo::world::World& World() {
  static const nanommo::world::World world =
      *nanommo::ReadWorld(NANOMMO_CONTENT);
  return world;
}

struct Meadows {
  Meadows()
      : own(nanommo::LandOf(World(), 0)),
        biome(*std::ranges::find(World().biomes(), own.biome(),
                                 &nanommo::world::Biome::name)),
        terrain(1 + own.seed(), nanommo::ShapeOf(World(), 0)),
        survey(terrain, own, 0),
        planted(nanommo::PlacePlants(terrain, survey, biome.plants())),
        flocks(terrain, survey, planted, biome, Shader{}) {}

  void Pass(float seconds, float dark,
            const std::vector<nanommo::Figure>& figures) {
    for (float t = 0.0f; t < seconds; t += kFrame) {
      flocks.Update(kFrame, terrain, eye, dark, figures);
    }
  }

  nanommo::world::Land own;
  nanommo::world::Biome biome;
  nanommo::Terrain terrain;
  nanommo::Survey survey;
  std::vector<nanommo::Planted> planted;
  nanommo::Flocks flocks;
  Vector3 eye{};
};

const nanommo::Flocks::Flock& Sitting(const Meadows& meadows) {
  return *std::ranges::find_if(
      meadows.flocks.flocks(), [&](const nanommo::Flocks::Flock& flock) {
        return meadows.biome.flyers(flock.kind).startle() > 0.0f;
      });
}

int InTheAir(const nanommo::Flocks::Flock& flock) {
  return static_cast<int>(std::ranges::count_if(
      flock.flyers, [](const nanommo::Flocks::Flyer& f) { return !f.sits; }));
}

TEST(Flocks, SitOnFreeGroundTheSameEachTime) {
  const Meadows meadows;
  const Meadows again;
  ASSERT_EQ(meadows.flocks.flocks().size(), again.flocks.flocks().size());
  ASSERT_GT(meadows.flocks.flocks().size(), 20u);
  for (std::size_t k = 0; k < meadows.flocks.flocks().size(); ++k) {
    const nanommo::Flocks::Flock& flock = meadows.flocks.flocks()[k];
    EXPECT_EQ(flock.home.x, again.flocks.flocks()[k].home.x);
    for (const nanommo::Flocks::Flyer& flyer : flock.flyers) {
      if (flyer.sits) {
        EXPECT_TRUE(meadows.terrain.Walkable(flyer.at.x, flyer.at.z));
        EXPECT_NEAR(flyer.at.y, meadows.terrain.Height(flyer.at.x, flyer.at.z),
                    1e-3f);
      }
    }
  }
}

TEST(Flocks, TakeOffFromAPlayerAndSettleAgain) {
  Meadows meadows;
  const nanommo::Flocks::Flock& flock = Sitting(meadows);
  const nanommo::world::Flyers& kind = meadows.biome.flyers(flock.kind);
  meadows.eye = {flock.home.x, 10.0f, flock.home.y + 14.0f};
  nanommo::Figure player{};
  player.position = {flock.home.x + 3.0f * kind.startle(), 0.0f, flock.home.y};
  meadows.Pass(2.0f, 0.0f, {player});
  EXPECT_EQ(InTheAir(flock), 0);

  player.position.x = flock.home.x + 0.5f * kind.startle();
  meadows.Pass(4.0f, 0.0f, {player});
  EXPECT_EQ(InTheAir(flock), static_cast<int>(kind.count()));
  for (const nanommo::Flocks::Flyer& flyer : flock.flyers) {
    EXPECT_GT(flyer.at.y - flyer.perch.y, 0.3f * kind.high());
  }

  meadows.Pass(30.0f, 0.0f, {});
  EXPECT_EQ(InTheAir(flock), 0);
}

TEST(Flocks, StayOnTheGroundForMonsters) {
  Meadows meadows;
  const nanommo::Flocks::Flock& flock = Sitting(meadows);
  meadows.eye = {flock.home.x, 10.0f, flock.home.y};
  nanommo::Figure monster{};
  monster.monster = true;
  monster.position = {flock.home.x, 0.0f, flock.home.y};
  meadows.Pass(3.0f, 0.0f, {monster});
  EXPECT_EQ(InTheAir(flock), 0);
}

TEST(Flocks, ShowByDayAlone) {
  Meadows meadows;
  const nanommo::Flocks::Flock& flock = Sitting(meadows);
  ASSERT_EQ(meadows.biome.flyers(flock.kind).hours(),
            nanommo::world::Flyers::DAY);
  meadows.eye = {flock.home.x, 4.0f, flock.home.y};
  meadows.Pass(0.1f, 0.0f, {});
  EXPECT_GT(meadows.flocks.triangles(), 0);
  meadows.Pass(0.1f, 1.0f, {});
  EXPECT_EQ(meadows.flocks.triangles(), 0);
}

}  // namespace
