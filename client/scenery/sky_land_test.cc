#include "client/scenery/sky_land.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <set>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "client/figures/lying_drops.h"
#include "client/platform/window.h"
#include "client/scenery/chunks.h"
#include "client/scenery/daylight.h"
#include "client/scenery/far_land.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/low_clouds.h"
#include "client/scenery/paving.h"
#include "client/scenery/rocks.h"
#include "client/scenery/survey.h"
#include "client/scenery/weather.h"
#include "client/sound/foley.h"
#include "common/content/world.h"
#include "common/protocol/drops.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"

namespace {

const nanommo::world::World& World() {
  static const nanommo::world::World world =
      *nanommo::ReadWorld(NANOMMO_CONTENT);
  return world;
}

struct Floating {
  Floating()
      : own(nanommo::LandOf(World(), 0)),
        sky(nanommo::ShapeOf(World(), 0)),
        look(nanommo::LookOf(0)),
        survey(sky.ground(), none, -1),
        paint(sky.ground(), look, World().biomes(0), survey),
        soil(sky.ground(), paint, nanommo::Paved(none),
             nanommo::EarthOf(look)) {}

  nanommo::world::Land own;
  nanommo::world::Land none;
  nanommo::SkyIslands sky;
  nanommo::Look look;
  nanommo::Survey survey;
  nanommo::GroundPaint paint;
  nanommo::Soil soil;
};

TEST(SkyLand, EndsItsTopsWhereTheGroundEnds) {
  const Floating floating;
  for (int k = 0; k < std::ssize(floating.sky.islands()); ++k) {
    nanommo::Triangles top;
    std::vector<Vector3> rim;
    nanommo::AddSkyTop(top, floating.sky, k, floating.soil, rim);
    ASSERT_GT(rim.size(), 20u);
    EXPECT_GT(top.size(), 50);
    for (std::size_t i = 0; i < rim.size(); ++i) {
      EXPECT_NEAR(floating.sky.Out(k, rim[i].x, rim[i].z), 0.0f, 1.0f);
      EXPECT_LT(Vector3Distance(rim[i], rim[(i + 1) % rim.size()]), 3.5f);
    }
  }
}

TEST(SkyLand, HangsItsRockBelowTheEdgeDownToTheTip) {
  const Floating floating;
  for (int k = 0; k < std::ssize(floating.sky.islands()); ++k) {
    const nanommo::SkyIsland& island = floating.sky.islands()[k];
    nanommo::Triangles top;
    std::vector<Vector3> rim;
    nanommo::AddSkyTop(top, floating.sky, k, floating.soil, rim);
    float highest = rim[0].y;
    for (const Vector3& at : rim) {
      highest = std::max(highest, at.y);
    }
    float lowest = highest;
    for (const nanommo::Face& face :
         nanommo::SkyUnderside(floating.sky, k, rim, floating.look,
                               nanommo::StonesOf(floating.own.stones()))) {
      for (const Vector3& at : {face.a, face.b, face.c}) {
        ASSERT_TRUE(std::isfinite(at.x + at.y + at.z));
        EXPECT_LT(at.y, highest + 0.5f);
        lowest = std::min(lowest, at.y);
      }
    }
    const float tip = island.height - floating.sky.spurs(k)[0].length;
    EXPECT_LE(lowest, tip);
    EXPECT_GT(lowest, tip - 0.4f * island.deep);
  }
}

TEST(SkyLand, MovesTheIslandsWithABobAlone) {
  nanommo::SkyIsland island{.bob = 0.5f, .seed = 3};
  float highest = 0.0f;
  float fastest = 0.0f;
  for (float t = 0.0f; t < 60.0f; t += 0.1f) {
    const float bob = nanommo::BobOf(island, t);
    highest = std::max(highest, std::abs(bob));
    fastest = std::max(fastest,
                       std::abs(nanommo::BobOf(island, t + 0.1f) - bob) / 0.1f);
  }
  EXPECT_NEAR(highest, 0.5f, 0.01f);
  EXPECT_LT(fastest, 0.3f);
  island.bob = 0.0f;
  EXPECT_EQ(nanommo::BobOf(island, 7.0f), 0.0f);
}

TEST(SkyLand, KeepsItsShadeOffTheTownsSquares) {
  const Floating floating;
  ASSERT_GT(floating.own.town().paving().squares_size(), 0);
  for (float day = 0.29f; day < 0.71f; day += 0.004f) {
    const std::array<float, 3> sun = nanommo::SunAt(day);
    const Vector2 slant{sun[0] / sun[1], sun[2] / sun[1]};
    for (const nanommo::SkyIsland& island : floating.sky.islands()) {
      for (const float height :
           {island.height, island.height - 0.5f * island.deep}) {
        const float x = island.x - height * slant.x;
        const float z = island.z - height * slant.y;
        for (const auto& square : floating.own.town().paving().squares()) {
          EXPECT_GT(std::hypot(x - square.x(), z - square.z()),
                    0.5f * square.across() + 0.8f * island.reach())
              << "island at " << island.x << ", " << island.z << ", day "
              << day;
        }
      }
    }
  }
}

struct Overhead {
  Overhead()
      : land(5, nanommo::ShapeOf(World(), 0)),
        island(land.sky()->islands()[0]),
        ground(std::max(land.Height(island.x, island.z),
                        nanommo::Terrain::kSeaLevel)),
        top(*land.sky()->Top(island.x, island.z)) {}

  nanommo::Terrain land;
  nanommo::SkyIsland island;
  float ground;
  float top;
};

TEST(SkyLand, LetsTheRainFallOnTheGroundBelow) {
  const Overhead at;
  const nanommo::Landing below = nanommo::LandingAt(
      at.land, at.island.x, at.island.z, at.ground + 1.0f, 1000.0f);
  EXPECT_FLOAT_EQ(below.at.y, at.ground);
  EXPECT_TRUE(below.hits);
  EXPECT_FALSE(below.snows);
}

TEST(SkyLand, IsRainedOnAboveTheSnowLine) {
  const Overhead at;
  const nanommo::Landing on = nanommo::LandingAt(
      at.land, at.island.x, at.island.z, at.top + 1.0f, at.top - 20.0f);
  EXPECT_NEAR(on.at.y, at.top, 1e-2f);
  EXPECT_TRUE(on.hits);
  EXPECT_FALSE(on.snows);

  const float past = at.island.x + at.island.reach() + 2.0f;
  const nanommo::Landing gap = nanommo::LandingAt(
      at.land, past, at.island.z, at.top + 1.0f, at.top - 20.0f);
  EXPECT_FALSE(gap.hits);
  EXPECT_FALSE(gap.snows);
  EXPECT_GT(gap.at.y, at.top - 20.0f);
}

TEST(SkyLand, IsSnowedOnAsTheSeaIsInWinter) {
  const Overhead at;
  constexpr float kEverywhere = nanommo::Belts::kEverywhere;
  const nanommo::Landing on = nanommo::LandingAt(
      at.land, at.island.x, at.island.z, at.top + 1.0f, kEverywhere);
  EXPECT_NEAR(on.at.y, at.top, 1e-2f);
  EXPECT_TRUE(on.snows);

  const float out = at.land.half_size() - 1.0f;
  ASSERT_LT(at.land.Height(out, out), nanommo::Terrain::kSeaLevel);
  const nanommo::Landing sea =
      nanommo::LandingAt(at.land, out, out, 5.0f, kEverywhere);
  EXPECT_FLOAT_EQ(sea.at.y, nanommo::Terrain::kSeaLevel);
  EXPECT_TRUE(sea.snows);
  EXPECT_FALSE(nanommo::LandingAt(at.land, out, out, 5.0f, 0.0f).snows);
}

TEST(SkyLand, SoundsAsGrassAndLeavesTheGroundBelowAsItIs) {
  const Overhead at;
  nanommo::IslandShape shape = nanommo::ShapeOf(World(), 0);
  shape.sky_islands.clear();
  const nanommo::Terrain bare(5, shape);
  EXPECT_EQ(nanommo::GroundAt(at.land, 0,
                              {.x = at.island.x,
                               .z = at.island.z,
                               .storey = nanommo::SkyIslands::kStorey}),
            nanommo::SoundOf(0).grass);
  for (float x = -20.0f; x <= 20.0f; x += 4.0f) {
    const nanommo::Position under{.x = at.island.x + x, .z = at.island.z};
    EXPECT_EQ(nanommo::GroundAt(at.land, 0, under),
              nanommo::GroundAt(bare, 0, under));
  }
}

TEST(SkyLand, IsSoftUnderLootAsIsTheGroundBelow) {
  const Overhead at;
  nanommo::protocol::Drops news;
  for (const int storey : {0, nanommo::SkyIslands::kStorey}) {
    nanommo::protocol::GroundItem& item = *news.add_items();
    item.set_id(static_cast<uint32_t>(storey) + 1);
    item.set_x_cm(static_cast<int32_t>(at.island.x * 100.0f));
    item.set_z_cm(static_cast<int32_t>(at.island.z * 100.0f));
    item.set_storey(storey);
    item.mutable_stack()->set_item(3);
  }
  nanommo::SeenDrops seen;
  const auto now = nanommo::SeenDrops::Clock::now();
  seen.Take(news, now);
  nanommo::LyingDrops drops;
  drops.Update(seen, seen.TakeTaken(), {}, at.land, 7, now, 0.1f);
  ASSERT_EQ(drops.shown().size(), 2u);
  for (const nanommo::LyingDrop& drop : drops.shown()) {
    EXPECT_TRUE(drop.soft) << drop.storey;
  }
}

TEST(LowClouds, LeaveTheViewOfTheTownClear) {
  const nanommo::Terrain terrain(5, nanommo::ShapeOf(World(), 0));
  const std::vector<nanommo::LowClouds::Spot> spots =
      nanommo::LowClouds::Spots(terrain);
  EXPECT_GT(spots.size(), 4u);
  for (const nanommo::LowClouds::Spot& spot : spots) {
    EXPECT_GT(std::hypot(spot.at.x, spot.at.z) - 0.5f * spot.length -
                  nanommo::LowClouds::kDrift,
              nanommo::LowClouds::kClear);
    EXPECT_LT(spot.at.y, 0.8f * terrain.sky()->lowest());
  }
}

TEST(FarLand, StartsAboveTheHeightsOfTheGround) {
  EXPECT_EQ(nanommo::AloftAt(2.0f), 0.0f);
  EXPECT_EQ(nanommo::AloftAt(14.0f), 0.0f);
  EXPECT_EQ(nanommo::AloftAt(60.0f), 1.0f);
  EXPECT_LT(nanommo::AloftAt(20.0f), nanommo::AloftAt(30.0f));
}

TEST(FarLand, ClearsTheAirWithTheHeight) {
  const nanommo::Atmosphere low = nanommo::LookOf(0).atmosphere;
  const nanommo::Atmosphere same = nanommo::AirAloft(low, 0.0f);
  EXPECT_EQ(same.fog_near, low.fog_near);
  EXPECT_EQ(same.fog_far, low.fog_far);
  const nanommo::Atmosphere high = nanommo::AirAloft(low, 1.0f);
  EXPECT_GT(high.fog_far, 500.0f);
  EXPECT_LT(high.fog_near, high.fog_far);
}

nanommo::Chunk::Sketch Bush(Vector3 at) {
  const Vector3 top = Vector3Add(at, {0.0f, 2.0f, 0.0f});
  const Vector3 a = Vector3Add(at, {1.0f, 0.0f, 0.0f});
  const Vector3 b = Vector3Add(at, {-1.0f, 0.0f, 1.0f});
  const Vector3 c = Vector3Add(at, {-1.0f, 0.0f, -1.0f});
  return {.faces = {{a, top, b, GREEN},
                    {b, top, c, GREEN},
                    {c, top, a, GREEN},
                    {a, b, c, GREEN}},
          .foot = at};
}

TEST(FarLand, StandsForTheChunksWithoutBuildings) {
  const auto window = nanommo::Window::Create(
      "test", 32, 32, nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const nanommo::Terrain terrain(1, nanommo::PlainShape(World()));
  const nanommo::world::Land none;
  const nanommo::Look look = nanommo::LookOf(0);
  const nanommo::Survey survey(terrain, none, -1);
  const nanommo::GroundPaint paint(terrain, look, World().biomes(0), survey);
  const nanommo::Soil soil(terrain, paint, nanommo::Paved(none),
                           nanommo::EarthOf(look));
  const int across = terrain.cells() / nanommo::kChunkCells;
  const int built = across * (across / 2) + across / 2;
  std::vector<nanommo::Chunk> chunks(across * across);
  chunks[built].built = true;
  const auto triangles = [&] {
    std::multiset<int> stands;
    int count = 0;
    const nanommo::FarLand far(terrain, soil, chunks, Shader{});
    for (const nanommo::FarLand::Sector& sector : far.sectors()) {
      stands.insert(sector.chunks.begin(), sector.chunks.end());
      for (const Model& model : sector.models) {
        count += model.meshes[0].triangleCount;
      }
    }
    EXPECT_EQ(std::ssize(stands), std::ssize(chunks) - 1);
    EXPECT_EQ(std::set<int>(stands.begin(), stands.end()).size(),
              stands.size());
    EXPECT_FALSE(stands.contains(built));
    return count;
  };
  const int bare = triangles();
  chunks[built + 1].sketches.push_back(Bush({20.0f, 5.0f, 20.0f}));

  EXPECT_EQ(triangles(), bare + 3);
  chunks[built + 1].sketches.push_back(
      {.faces = {}, .foot = {24.0f, 5.0f, 20.0f}, .girth = 0.4f});
  EXPECT_EQ(triangles(), bare + 3);
}

}  // namespace
