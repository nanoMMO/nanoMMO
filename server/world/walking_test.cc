#include "server/world/walking.h"

#include <cmath>

#include "gtest/gtest.h"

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
