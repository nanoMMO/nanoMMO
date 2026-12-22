#include "client/scenery/lilies.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "client/scenery/sea.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

constexpr int kMeadows = 0;

const nanommo::world::World& World() {
  static const nanommo::world::World world =
      *nanommo::ReadWorld(NANOMMO_CONTENT);
  return world;
}

const nanommo::world::Lake& MeadowsLake() {
  return World().lands(kMeadows).lake();
}

nanommo::Terrain Meadows(uint32_t seed) {
  return nanommo::Terrain(seed, nanommo::ShapeOf(World(), kMeadows));
}

TEST(Lilies, FloatApartInShallowWaterForEachSeed) {
  for (const uint32_t seed : {1u, 2u, 7u, 1955u}) {
    const nanommo::Terrain terrain = Meadows(seed);
    const std::vector<nanommo::Lily> lilies =
        nanommo::PlaceLilies(terrain, MeadowsLake());
    EXPECT_GT(lilies.size(), 60u);
    EXPECT_LE(lilies.size(), MeadowsLake().lilies().count());
    for (const nanommo::Lily& lily : lilies) {
      const float depth = nanommo::Terrain::kSeaLevel -
                          terrain.Height(lily.home.x, lily.home.y);
      EXPECT_GE(depth, 0.3f);
      EXPECT_LE(depth, 1.5f);
    }
    EXPECT_TRUE(std::ranges::any_of(lilies, [](const nanommo::Lily& lily) {
      return lily.bloom.has_value();
    }));
  }
}

TEST(Lilies, StayOutOfALakeWithoutThem) {
  const nanommo::Terrain terrain = Meadows(1);
  nanommo::world::Lake bare = MeadowsLake();
  bare.clear_lilies();
  EXPECT_TRUE(nanommo::PlaceLilies(terrain, bare).empty());
}

TEST(WaterAt, SlopesAsItRises) {
  const nanommo::Terrain terrain = Meadows(1);
  const nanommo::Liquid& sea = nanommo::LookOf(kMeadows).sea;
  const Vector3 here = nanommo::WaterAt(terrain, sea, 300.3f, 250.2f, 4.0f);
  const Vector3 there = nanommo::WaterAt(terrain, sea, 300.4f, 250.2f, 4.0f);
  EXPECT_LE(std::abs(here.y), sea.height);
  EXPECT_NEAR(there.y - here.y, 0.1f * here.x, 0.001f);
}

}  // namespace
