#include "client/net/interpolation.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "gtest/gtest.h"

namespace {
nanommo::protocol::World At(double sent, float x) {
  nanommo::protocol::World world;
  world.set_sent(static_cast<int64_t>(sent * 1e6));
  world.set_you(2);
  for (const uint32_t id : {1u, 2u}) {
    nanommo::protocol::Player* player = world.add_players();
    player->set_id(id);
    player->set_x_cm(static_cast<int32_t>(std::lround(x * 100.0f)));
    player->set_drawn_x(x);
  }
  return world;
}

}  // namespace

TEST(Interpolation, DrawsOthersBetweenTheWorldsAMomentAgo) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  const nanommo::protocol::World newest = At(5.10, 2.0f);
  interpolation.Add(newest, 1005.13);

  const nanommo::protocol::World shown = interpolation.Shown(newest, 1005.155);
  EXPECT_NEAR(shown.players(0).drawn_x(), 0.5f, 1e-4f);
  EXPECT_FLOAT_EQ(shown.players(1).drawn_x(), 2.0f);
}

TEST(Interpolation, SaysWhenItDrawsOnTheServersClock) {
  nanommo::Interpolation interpolation;
  EXPECT_EQ(interpolation.Drawn(1005.0), 0);
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);

  EXPECT_EQ(interpolation.Drawn(1005.155), 5'025'000);
}

TEST(Interpolation, LearnsTheClocksFromTheQuickestWorld) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.12);
  const nanommo::protocol::World newest = At(5.10, 2.0f);
  interpolation.Add(newest, 1005.13);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.155).players(0).drawn_x(), 0.5f,
              1e-4f);
}

TEST(Interpolation, FillsInAWorldAsItsPartsCome) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  nanommo::protocol::World first_part = At(5.05, 1.0f);
  first_part.clear_players();
  interpolation.Add(first_part, 1005.08);
  const nanommo::protocol::World whole = At(5.05, 1.0f);
  interpolation.Add(whole, 1005.10);

  EXPECT_NEAR(interpolation.Shown(whole, 1005.155).players(0).drawn_x(), 0.5f,
              1e-4f);
}

TEST(Interpolation, CarriesThemOnAWhileWhenAWorldIsLost) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  const nanommo::protocol::World newest = At(5.10, 2.0f);
  interpolation.Add(newest, 1005.13);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.28).players(0).drawn_x(), 3.0f,
              1e-4f);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.43).players(0).drawn_x(), 4.0f,
              1e-4f);
}

nanommo::protocol::World Held(double sent, float x) {
  nanommo::protocol::World world = At(sent, x);
  world.add_held_players(1);
  return world;
}

TEST(Interpolation, DrawsOneHeldBackBetweenTheWorldsItCameIn) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(Held(5.05, 0.0f), 1005.08);
  interpolation.Add(Held(5.10, 0.0f), 1005.13);
  const nanommo::protocol::World newest = At(5.15, 3.0f);
  interpolation.Add(newest, 1005.18);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.205).players(0).drawn_x(), 1.5f,
              1e-4f);
}

TEST(Interpolation, CarriesOnOneHeldBackForUpToHalfASecond) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  nanommo::protocol::World newest;
  for (int world = 2; world <= 12; ++world) {
    newest = Held(5.00 + 0.05 * world, 1.0f);
    interpolation.Add(newest, 1005.03 + 0.05 * world);
  }

  EXPECT_NEAR(interpolation.Shown(newest, 1005.43).players(0).drawn_x(), 6.0f,
              1e-3f);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.73).players(0).drawn_x(), 11.0f,
              1e-3f);
}

TEST(Interpolation, ClosesOnTheirPlaceAfterAWrongGuess) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.00);
  interpolation.Add(At(5.05, 0.2f), 1005.05);
  nanommo::protocol::World newest;
  float before = 0.0f;
  float most = 0.0f;
  for (int frame = 7; frame <= 40; ++frame) {
    if (frame == 14) {
      newest = At(5.20, 0.2f);
      interpolation.Add(newest, 1005.20);
    } else if (frame < 14) {
      newest = Held(5.05, 0.2f);
    }
    const float x =
        interpolation.Shown(newest, 1005.0 + frame / 60.0).players(0).drawn_x();
    if (frame > 7) {
      most = std::max(most, std::abs(x - before));
    }
    before = x;
  }
  EXPECT_LT(most, 0.09f);
  EXPECT_NEAR(before, 0.2f, 0.01f);
}

TEST(Interpolation, KeepsOneHeldForLongWhereItWasCarriedTo) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.00);
  interpolation.Add(At(5.05, 0.1f), 1005.05);
  float before = 0.0f;
  float least = 1.0f;
  for (int world = 2; world <= 40; ++world) {
    const nanommo::protocol::World newest = Held(5.00 + 0.05 * world, 0.1f);
    interpolation.Add(newest, 1005.00 + 0.05 * world);
    const float x = interpolation.Shown(newest, 1005.00 + 0.05 * world)
                        .players(0)
                        .drawn_x();
    least = std::min(least, x - before);
    before = x;
  }
  EXPECT_NEAR(before, 1.1f, 0.01f);
  EXPECT_GT(least, -1e-3f);
}

TEST(Interpolation, WaitsWhereOneComesInUntilItDoes) {
  nanommo::Interpolation interpolation;
  nanommo::protocol::World empty;
  for (const double sent : {4.90, 4.95}) {
    empty.set_sent(static_cast<int64_t>(sent * 1e6));
    interpolation.Add(empty, 1000.0 + sent);
  }
  interpolation.Add(At(5.00, 2.0f), 1005.00);
  const nanommo::protocol::World newest = At(5.05, 3.0f);
  interpolation.Add(newest, 1005.05);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.06).players(0).drawn_x(), 2.0f,
              1e-4f);
}

TEST(Interpolation, LeapsAtOnce) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.00);
  const nanommo::protocol::World newest = At(5.05, 50.0f);
  interpolation.Add(newest, 1005.05);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.13).players(0).drawn_x(), 0.0f,
              1e-4f);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.16).players(0).drawn_x(), 50.0f,
              1e-4f);
}

TEST(Interpolation, LeavesOneStandingStillWhereItStands) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  interpolation.Add(At(5.10, 1.0f), 1005.13);
  const nanommo::protocol::World newest = At(5.15, 1.0f);
  interpolation.Add(newest, 1005.18);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.255).players(0).drawn_x(), 1.0f,
              1e-4f);
}
