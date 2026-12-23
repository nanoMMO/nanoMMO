#include "client/figures/blasts.h"

#include <algorithm>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "common/terrain/terrain.h"

TEST(Blasts, StandStillAtTheirPeak) {
  const float before = nanommo::Frozen(0.12f) - nanommo::Frozen(0.1f);
  const float peak = nanommo::Frozen(0.24f) - nanommo::Frozen(0.22f);
  const float after = nanommo::Frozen(0.42f) - nanommo::Frozen(0.4f);

  EXPECT_NEAR(before, 0.02f, 1e-5f);
  EXPECT_LT(peak, 0.005f);
  EXPECT_NEAR(after, 0.02f, 1e-5f);
}

TEST(Blasts, DrawFewerPiecesFromAfar) {
  EXPECT_EQ(nanommo::Seen(40, 15.0f), 40);
  EXPECT_EQ(nanommo::Seen(40, 60.0f), 20);
  EXPECT_EQ(nanommo::Seen(40, 500.0f), 14);
  EXPECT_EQ(nanommo::Seen(0, 15.0f), 0);
}

TEST(Blasts, ThrowPiecesThatBounceAndComeToRestOnTheGround) {
  const nanommo::Terrain terrain;
  const Vector3 from = {0.0f, terrain.Height(0.0f, 0.0f) + 0.3f, 0.0f};
  const Vector3 velocity = {3.0f, 6.0f, 0.0f};
  int bounces = 0;
  float rose = 0.0f;
  float last = from.y;
  for (float t = 0.0f; t < 4.0f; t += 0.01f) {
    const Vector3 at = nanommo::FlightOf(terrain, from, velocity, t).at;
    EXPECT_GE(at.y, terrain.Height(at.x, at.z) - 0.01f);
    const float rises = at.y - last;
    bounces += rose < 0.0f && rises > 0.0f ? 1 : 0;
    rose = rises;
    last = at.y;
  }

  EXPECT_GE(bounces, 1);
  const nanommo::Flight done = nanommo::FlightOf(terrain, from, velocity, 4.0f);
  EXPECT_TRUE(done.rests);
  EXPECT_NEAR(done.at.y, terrain.Height(done.at.x, done.at.z), 0.05f);
}
