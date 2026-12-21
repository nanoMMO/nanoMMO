#include "server/world/walking.h"

#include <cmath>

#include "gtest/gtest.h"

#include "common/terrain/terrain.h"

TEST(Walking, GoesAlongTheDirectionAtTheSpeed) {
  const nanommo::Terrain flat;
  nanommo::Coordinate x = 0.0f;
  nanommo::Coordinate z = 0.0f;
  nanommo::WalkAlong(flat, x, z, 1.0f, 0.0f, false, 0.5f);
  EXPECT_EQ(x, nanommo::kWalkSpeed * 0.5f);
  nanommo::WalkAlong(flat, x, z, 0.0f, -1.0f, true, 1.0f);
  EXPECT_EQ(z, -nanommo::kRunSpeed);
}

TEST(Walking, GoesNoFasterOnADiagonal) {
  const nanommo::Terrain flat;
  nanommo::Coordinate x = 0.0f;
  nanommo::Coordinate z = 0.0f;
  nanommo::WalkAlong(flat, x, z, 1.0f, 1.0f, true, 1.0f);
  EXPECT_NEAR(std::hypot(x.metres(), z.metres()), nanommo::kRunSpeed, 0.001f);
  EXPECT_EQ(x, z);
  x = 0.0f;
  z = 0.0f;
  nanommo::WalkAlong(flat, x, z, 0.5f, 0.0f, false, 1.0f);
  EXPECT_EQ(x, nanommo::kWalkSpeed * 0.5f);
}

TEST(Walking, StopsAtTheEdge) {
  const nanommo::Terrain flat;
  nanommo::Coordinate x = flat.edge() - 0.1f;
  nanommo::Coordinate z = 0.0f;
  nanommo::WalkAlong(flat, x, z, 1.0f, 0.0f, true, 1.0f);
  EXPECT_EQ(x, flat.edge());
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

  nanommo::Coordinate x = 0.0f;
  nanommo::Coordinate z = 0.0f;
  nanommo::Walk(flat, x, z, 2.0f, 0.0f, &built);
  EXPECT_GT(x.metres(), 1.09f);
  EXPECT_LT(x.metres(), 1.1f);
  EXPECT_EQ(z, 0.0f);
  for (const float step : {0.05f, 0.3f}) {
    nanommo::Coordinate near_x = 0.0f;
    for (int stepped = 0; stepped < 100; ++stepped) {
      nanommo::Walk(flat, near_x, z, near_x + step, 0.0f, &built);
    }
    EXPECT_NEAR(near_x.metres(), 1.1f, 0.005f) << step;
  }
  nanommo::Walk(flat, x, z, 2.0f, 1.0f, &built);
  EXPECT_GT(x.metres(), 1.09f);
  EXPECT_LT(x.metres(), 1.1f);
  EXPECT_EQ(z, 1.0f);
  nanommo::Walk(flat, x, z, 2.0f, 1.0f);
  EXPECT_EQ(x, 2.0f);
}
