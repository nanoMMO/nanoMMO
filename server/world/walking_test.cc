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
  // To the nearest millimetre each way.
  EXPECT_NEAR(std::hypot(x.metres(), z.metres()), nanommo::kRunSpeed, 0.001f);
  EXPECT_EQ(x, z);
  // A direction shorter than one, a stick pushed half way, still goes slower.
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
  // A wall a metre thick along x = 2, and a column with a radius of half a
  // metre at x = -2, which hold off a body with a radius of 0.4 m.
  const nanommo::Built built{.walls = {{.from = {.x = 2.0f, .z = -3.0f},
                                        .to = {.x = 2.0f, .z = 3.0f},
                                        .thickness = 1.0f}},
                             .columns = {{.at = {.x = -2.0f}, .radius = 0.5f}}};
  EXPECT_FALSE(nanommo::Blocks(built, 0.0f, 0.0f));
  EXPECT_TRUE(nanommo::Blocks(built, 1.2f, 0.0f));
  EXPECT_FALSE(nanommo::Blocks(built, 1.0f, 0.0f));
  EXPECT_TRUE(nanommo::Blocks(built, -1.2f, 0.0f));
  EXPECT_FALSE(nanommo::Blocks(built, -1.0f, 0.0f));
  // Past a wall's end, it holds nobody.
  EXPECT_FALSE(nanommo::Blocks(built, 2.0f, 4.0f));

  // A step into the wall goes up to it, within a few millimetres of where the
  // body touches it at x = 1.1, whatever the step's length, which keeps the
  // server's steps and the client's shorter ones together.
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
  // Slid along z, and held against the wall along x.
  nanommo::Walk(flat, x, z, 2.0f, 1.0f, &built);
  EXPECT_GT(x.metres(), 1.09f);
  EXPECT_LT(x.metres(), 1.1f);
  EXPECT_EQ(z, 1.0f);
  // Without what's built, the same step goes through.
  nanommo::Walk(flat, x, z, 2.0f, 1.0f);
  EXPECT_EQ(x, 2.0f);
}
