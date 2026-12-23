#include "server/world/walking.h"

#include <cmath>
#include <utility>

#include "gtest/gtest.h"

#include "common/terrain/sky_islands.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

TEST(Walking, GoesAlongTheDirectionAtTheSpeed) {
  const nanommo::Terrain flat;
  nanommo::Position at;
  nanommo::WalkAlong(flat, at, 1.0f, 0.0f, false, 0.5f);
  EXPECT_EQ(at.x, nanommo::kWalkSpeed * 0.5f);
  nanommo::WalkAlong(flat, at, 0.0f, -1.0f, true, 1.0f);
  EXPECT_EQ(at.z, -nanommo::kRunSpeed);
}

TEST(Walking, GoesNoFasterOnADiagonal) {
  const nanommo::Terrain flat;
  nanommo::Position at;
  nanommo::WalkAlong(flat, at, 1.0f, 1.0f, true, 1.0f);
  EXPECT_NEAR(std::hypot(at.x.metres(), at.z.metres()), nanommo::kRunSpeed,
              0.001f);
  EXPECT_EQ(at.x, at.z);
  at = {};
  nanommo::WalkAlong(flat, at, 0.5f, 0.0f, false, 1.0f);
  EXPECT_EQ(at.x, nanommo::kWalkSpeed * 0.5f);
}

TEST(Walking, StopsAtTheEdge) {
  const nanommo::Terrain flat;
  nanommo::Position at{.x = flat.edge() - 0.1f};
  nanommo::WalkAlong(flat, at, 1.0f, 0.0f, true, 1.0f);
  EXPECT_EQ(at.x, flat.edge());
}

TEST(Walking, StopsAtWallsAndColumnsAndSlidesAlongThem) {
  const nanommo::Terrain flat;
  const nanommo::Built built{.walls = {{.from = {.x = 2.0f, .z = -3.0f},
                                        .to = {.x = 2.0f, .z = 3.0f},
                                        .thickness = 1.0f}},
                             .columns = {{.at = {.x = -2.0f}, .radius = 0.5f}}};
  EXPECT_FALSE(nanommo::Blocks(built, 0.0f, 0.0f));
  EXPECT_TRUE(nanommo::Blocks(built, 1.2f, 0.0f));
  EXPECT_FALSE(nanommo::Blocks(built, 1.0f, 0.0f));
  EXPECT_TRUE(nanommo::Blocks(built, -1.2f, 0.0f));
  EXPECT_FALSE(nanommo::Blocks(built, -1.0f, 0.0f));
  EXPECT_FALSE(nanommo::Blocks(built, 2.0f, 4.0f));

  nanommo::Position at;
  nanommo::Walk(flat, at, 2.0f, 0.0f, &built);
  EXPECT_GT(at.x.metres(), 1.09f);
  EXPECT_LT(at.x.metres(), 1.1f);
  EXPECT_EQ(at.z, 0.0f);
  for (const float step : {0.05f, 0.3f}) {
    nanommo::Position near;
    for (int stepped = 0; stepped < 100; ++stepped) {
      nanommo::Walk(flat, near, near.x + step, 0.0f, &built);
    }
    EXPECT_NEAR(near.x.metres(), 1.1f, 0.005f) << step;
  }
  nanommo::Walk(flat, at, 2.0f, 1.0f, &built);
  EXPECT_GT(at.x.metres(), 1.09f);
  EXPECT_LT(at.x.metres(), 1.1f);
  EXPECT_EQ(at.z, 1.0f);
  nanommo::Walk(flat, at, 2.0f, 1.0f);
  EXPECT_EQ(at.x, 2.0f);
}

TEST(Walking, RoundsOffToWholeCentimetersOutOfTheWallsOfAStorey) {
  nanommo::StoreyPlan plan;
  plan.floors.push_back({.storey = 1,
                         .x0 = 40.0f,
                         .z0 = -5.0f,
                         .x1 = 60.0f,
                         .z1 = 5.0f,
                         .low = 30.0f,
                         .high = 30.0f});
  plan.solids.push_back({.x = 50.0f,
                         .half_x = 0.997f,
                         .half_z = 5.0f,
                         .low = 30.0f,
                         .high = 33.0f});
  nanommo::IslandShape shape;
  shape.storeys = {plan};
  const nanommo::Terrain walled(1, shape);
  nanommo::Position at{.x = 45.0f, .z = 0.0f, .storey = 1};
  for (int tick = 0; tick < 60; ++tick) {
    nanommo::WalkAlong(walled, at, 1.0f, 0.013f, true, 0.05f);
    nanommo::RoundOff(walled, at);
    ASSERT_EQ(at.x.millimetres() % 10, 0) << tick;
    ASSERT_EQ(at.z.millimetres() % 10, 0) << tick;
    ASSERT_TRUE(walled.Walkable(at)) << tick;
  }
  EXPECT_NEAR(at.x.metres(), 48.6f, 0.0101f);

  const nanommo::Terrain flat;
  nanommo::Position exact{.x = 1.234f};
  nanommo::RoundOff(flat, exact);
  EXPECT_EQ(exact.x, 1.234f);
}

TEST(Walking, KeepsToMillimetersAwayFromAStorey) {
  nanommo::StoreyPlan plan;
  plan.floors.push_back(
      {.storey = 1, .x0 = 40.0f, .x1 = 60.0f, .z1 = 5.0f, .low = 30.0f});
  nanommo::IslandShape shape;
  const nanommo::Terrain bare(1, shape);
  shape.storeys = {plan};
  const nanommo::Terrain floored(1, shape);
  nanommo::Position at;
  for (float x = -60.0f; x < 0.0f; x += 2.0f) {
    const nanommo::Position start{.x = x, .z = 3.0f};
    nanommo::Position end = start;
    for (int tick = 0; tick < 60; ++tick) {
      nanommo::WalkAlong(bare, end, 0.7f, 0.3f, true, 0.05f);
    }
    if (bare.Walkable(start) && end.x - start.x > 6.0f) {
      at = start;
      break;
    }
  }
  ASSERT_NE(at, nanommo::Position());
  nanommo::Position same = at;
  int between_centimeters = 0;
  for (int tick = 0; tick < 60; ++tick) {
    nanommo::WalkAlong(floored, at, 0.7f, 0.3f, true, 0.05f);
    nanommo::RoundOff(floored, at);
    nanommo::WalkAlong(bare, same, 0.7f, 0.3f, true, 0.05f);
    nanommo::RoundOff(bare, same);
    ASSERT_EQ(at, same) << tick;
    between_centimeters += at.x.millimetres() % 10 != 0 ? 1 : 0;
  }
  EXPECT_GT(between_centimeters, 30);
}

TEST(Walking, GoesOverAFloatingIslandUpToItsEdge) {
  nanommo::IslandShape shape;
  shape.sky_islands = {{.x = 30.0f,
                        .z = 20.0f,
                        .height = 80.0f,
                        .across = 40.0f,
                        .deep = 20.0f,
                        .ragged = 0.2f,
                        .hills = 3.0f,
                        .seed = 4}};
  const nanommo::Terrain land(1, shape);
  for (const auto& [way_x, way_z] :
       {std::pair{1.0f, 0.0f}, {0.6f, 0.8f}, {-0.6f, 0.8f}, {0.0f, -1.0f}}) {
    nanommo::Position at{
        .x = 30.0f, .z = 20.0f, .storey = nanommo::SkyIslands::kStorey};
    const float before = land.sky()->Out(0, 30.0f, 20.0f);
    EXPECT_LT(before, -10.0f);
    for (int tick = 0; tick < 100; ++tick) {
      nanommo::WalkAlong(land, at, way_x, way_z, true, 0.05f);
      nanommo::RoundOff(land, at);
      ASSERT_TRUE(land.Walkable(at)) << tick;
      ASSERT_NEAR(land.Height(at), 80.0f, 5.0f) << tick;
    }
    EXPECT_EQ(at.storey, nanommo::SkyIslands::kStorey);
    EXPECT_NEAR(land.sky()->Out(0, at.x.metres(), at.z.metres()), 0.0f, 0.1f);
  }
}
