#include "client/net/prediction.h"

#include <algorithm>

#include "gtest/gtest.h"

#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace {
constexpr float kTick = 0.05f;

}  // namespace

TEST(Prediction, WalksYouAtOnceOnceTheServerHasPlacedYou) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Walk(flat, 1, 1.0f, 0.0f, false, kTick);
  EXPECT_EQ(prediction.x(), nanommo::kWalkSpeed * kTick);
  EXPECT_EQ(prediction.pending(), 1u);
}

TEST(Prediction, WalksAgainThroughWhatTheServerHasntApplied) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  for (uint32_t sequence = 1; sequence <= 3; ++sequence) {
    prediction.Walk(flat, sequence, 1.0f, 0.0f, false, kTick);
  }
  prediction.Correct(flat, {.x = nanommo::kWalkSpeed * kTick, .z = 0.0f}, 1,
                     kTick);
  EXPECT_EQ(prediction.x(), 3 * nanommo::kWalkSpeed * kTick);
  EXPECT_EQ(prediction.pending(), 2u);
  EXPECT_FLOAT_EQ(prediction.shown_x(), prediction.x().metres());
}

TEST(Prediction, WalksYouAtThePaceOfYourMount) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.set_pace({.walk = 2.0f, .run = 6.0f});
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Walk(flat, 1, 1.0f, 0.0f, true, kTick);
  prediction.Walk(flat, 2, 1.0f, 0.0f, false, kTick);
  EXPECT_NEAR(prediction.x().metres(), 8.0f * kTick, 0.002f);
  prediction.Correct(flat, {.x = 6.0f * kTick, .z = 0.0f}, 1, kTick);
  EXPECT_NEAR(prediction.x().metres(), 8.0f * kTick, 0.002f);
}

TEST(Prediction, TheServerWinsAndTheDifferenceFades) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  for (uint32_t sequence = 1; sequence <= 3; ++sequence) {
    prediction.Walk(flat, sequence, 1.0f, 0.0f, false, kTick);
  }
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 1, kTick);
  EXPECT_EQ(prediction.x(), 2 * nanommo::kWalkSpeed * kTick);
  EXPECT_FLOAT_EQ(prediction.shown_x(), 3 * nanommo::kWalkSpeed * kTick);
  prediction.Settle(1.0f);
  EXPECT_NEAR(prediction.shown_x(), prediction.x().metres(), 1e-6f);
}

TEST(Prediction, TheDifferenceClosesAtAnEvenPace) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Correct(flat, {.x = 1.0f, .z = 0.0f}, 0, kTick);
  EXPECT_FLOAT_EQ(prediction.shown_x(), 0.0f);
  prediction.Settle(0.05f);
  EXPECT_NEAR(prediction.shown_x(), 0.5f, 1e-5f);
  prediction.Settle(0.05f);
  EXPECT_FLOAT_EQ(prediction.shown_x(), 1.0f);
}

TEST(Prediction, WhileTheServerSteersYouYouMoveSteadily) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  constexpr float kStep = 0.25f;
  constexpr float kFrame = 1.0f / 60.0f;
  float drawn = prediction.shown_x();
  float least = 1.0f;
  float most = 0.0f;
  for (int tick = 1; tick <= 20; ++tick) {
    prediction.Correct(flat, {.x = tick * kStep, .z = 0.0f}, 0, kTick);
    for (int frame = 0; frame < 3; ++frame) {
      prediction.Settle(kFrame);
      if (tick > 10) {
        least = std::min(least, prediction.shown_x() - drawn);
        most = std::max(most, prediction.shown_x() - drawn);
      }
      drawn = prediction.shown_x();
    }
  }
  EXPECT_NEAR(least, kStep / 3.0f, 0.02f);
  EXPECT_NEAR(most, kStep / 3.0f, 0.02f);
}

TEST(Prediction, YouAreDrawnBetweenTicks) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Lead(flat, 1.0f, 0.0f, false, kTick / 2.0f);
  EXPECT_EQ(prediction.x(), 0.0f);
  EXPECT_FLOAT_EQ(prediction.shown_x(), nanommo::kWalkSpeed * kTick / 2.0f);
  prediction.Walk(flat, 1, 1.0f, 0.0f, false, kTick);
  prediction.Lead(flat, 1.0f, 0.0f, false, 0.0f);
  EXPECT_FLOAT_EQ(prediction.shown_x(), nanommo::kWalkSpeed * kTick);
}

TEST(Prediction, AJumpIsntFaded) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Correct(flat, {.x = 40.0f, .z = 0.0f}, 0, kTick);
  EXPECT_FLOAT_EQ(prediction.shown_x(), 40.0f);
}

TEST(Prediction, MovesYouAsTheServerSaysWhileItSteersYou) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 1.0f, .z = 2.0f}, 0, kTick);
  nanommo::protocol::World world;
  world.set_you(7);
  world.set_steered(true);
  nanommo::protocol::Player* you = world.add_players();
  you->set_id(7);
  you->set_motion(nanommo::protocol::MOTION_RUN);
  you->set_yaw(0.5f);

  const nanommo::protocol::World shown =
      nanommo::Predicted(world, prediction, 0.0f, 0.0f, false);
  EXPECT_EQ(shown.players(0).motion(), nanommo::protocol::MOTION_RUN);
  EXPECT_FLOAT_EQ(shown.players(0).yaw(), 0.5f);
  EXPECT_FLOAT_EQ(shown.players(0).drawn_x(), 1.0f);

  world.set_steered(false);
  EXPECT_EQ(nanommo::Predicted(world, prediction, 0.0f, 0.0f, false)
                .players(0)
                .motion(),
            nanommo::protocol::MOTION_IDLE);
}
