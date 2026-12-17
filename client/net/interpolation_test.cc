#include "client/net/interpolation.h"

#include <cmath>
#include <cstdint>

#include "gtest/gtest.h"

namespace {

// A world sent at the time, in seconds on the server's clock, with player 1
// and player 2, who's you, at x, as Parts gives it, from the land's middle
// and drawn there.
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
  // The server's clock is 1000 s behind ours, and each world takes 30 ms.
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  const nanommo::protocol::World newest = At(5.10, 2.0f);
  interpolation.Add(newest, 1005.13);

  // At 1005.155 on our clock, kDelay ago on the server's is 5.025: halfway
  // from the first world to the second.
  const nanommo::protocol::World shown = interpolation.Shown(newest, 1005.155);
  EXPECT_NEAR(shown.players(0).drawn_x(), 0.5f, 1e-4f);
  // You're the prediction's, so where the newest world has you.
  EXPECT_FLOAT_EQ(shown.players(1).drawn_x(), 2.0f);
}

TEST(Interpolation, SaysWhenItDrawsOnTheServersClock) {
  nanommo::Interpolation interpolation;
  EXPECT_EQ(interpolation.Drawn(1005.0), 0);
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);

  // As above: at 1005.155 on our clock, it draws 5.025 on the server's.
  EXPECT_EQ(interpolation.Drawn(1005.155), 5'025'000);
}

TEST(Interpolation, LearnsTheClocksFromTheQuickestWorld) {
  nanommo::Interpolation interpolation;
  // The second world was held up 40 ms more on the way than the others.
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
  // The next world's first part has nobody in it, and its second, a frame
  // later, has them.
  nanommo::protocol::World first_part = At(5.05, 1.0f);
  first_part.clear_players();
  interpolation.Add(first_part, 1005.08);
  const nanommo::protocol::World whole = At(5.05, 1.0f);
  interpolation.Add(whole, 1005.10);

  // Halfway between the two worlds, with the clock from the first part.
  EXPECT_NEAR(interpolation.Shown(whole, 1005.155).players(0).drawn_x(), 0.5f,
              1e-4f);
}

TEST(Interpolation, CarriesThemOnAWhileWhenAWorldIsLost) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  const nanommo::protocol::World newest = At(5.10, 2.0f);
  interpolation.Add(newest, 1005.13);

  // The world sent at 5.15 is lost: at 5.15, they go on the way they were.
  EXPECT_NEAR(interpolation.Shown(newest, 1005.28).players(0).drawn_x(), 3.0f,
              1e-4f);
  // And stop kMostAhead past the newest, at 5.20, to wait.
  EXPECT_NEAR(interpolation.Shown(newest, 1005.43).players(0).drawn_x(), 4.0f,
              1e-4f);
}

// As At, with player 1, the one the server holds back, in held_players.
nanommo::protocol::World Held(double sent, float x) {
  nanommo::protocol::World world = At(sent, x);
  world.add_held_players(1);
  return world;
}

TEST(Interpolation, DrawsOneHeldBackBetweenTheWorldsItCameIn) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  // Held back from the next two worlds, where the client keeps it where it
  // was, and back in the third, three metres on.
  interpolation.Add(Held(5.05, 0.0f), 1005.08);
  interpolation.Add(Held(5.10, 0.0f), 1005.13);
  const nanommo::protocol::World newest = At(5.15, 3.0f);
  interpolation.Add(newest, 1005.18);

  // At 5.075 on the server's clock, halfway: it walked on all the while.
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

  // At 5.30, a quarter of a second past its last world, on the way it was
  // going, where one in the worlds it came in would wait at 5.15.
  EXPECT_NEAR(interpolation.Shown(newest, 1005.43).players(0).drawn_x(), 6.0f,
              1e-3f);
  // And it waits half a second past its last, at 5.55.
  EXPECT_NEAR(interpolation.Shown(newest, 1005.73).players(0).drawn_x(), 11.0f,
              1e-3f);
}

TEST(Interpolation, LeavesOneStandingStillWhereItStands) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  // It stops at 1, and the next worlds have it still, as the client has it,
  // rather than held back.
  interpolation.Add(At(5.10, 1.0f), 1005.13);
  const nanommo::protocol::World newest = At(5.15, 1.0f);
  interpolation.Add(newest, 1005.18);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.255).players(0).drawn_x(), 1.0f,
              1e-4f);
}
