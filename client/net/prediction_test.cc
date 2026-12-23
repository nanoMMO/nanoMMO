#include "client/net/prediction.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <random>
#include <tuple>

#include <raymath.h>
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "common/terrain/storeys.h"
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

TEST(Prediction, GoesUpAndDownACastlesStairsWithTheServer) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int land = nanommo::LandNamed("Candlemere");
  const nanommo::Terrain castle(1 + nanommo::Lands()[land].seed,
                                nanommo::ShapeOf(world, land));
  const nanommo::Storeys::Bounds in = castle.castle()->bounds();
  std::mt19937 random(9);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  constexpr uint32_t kLate = 4;
  const auto slope = [&](nanommo::Position at) {
    const auto height = [&](float dx, float dz) {
      const auto floor = [&](float x, float z) {
        return castle.storeys()->Height(at.storey, at.x.metres() + x,
                                        at.z.metres() + z);
      };
      return floor(dx, dz).value_or(floor(0.0f, 0.0f).value_or(0.0f));
    };
    return Vector2{height(0.2f, 0.0f) - height(-0.2f, 0.0f),
                   height(0.0f, 0.2f) - height(0.0f, -0.2f)};
  };
  int climbed = 0;
  int exact = 0;
  int walks = 0;
  while (walks < 120) {
    nanommo::Position server{
        .x = std::lerp(in.x0, in.x1, unit(random)),
        .z = std::lerp(in.z0, in.z1, unit(random)),
        .storey = static_cast<int>(8.0f * unit(random)) - 1};
    const bool on_stairs = walks % 2 == 0;
    if (!castle.Walkable(server) ||
        (on_stairs && (Vector2Length(slope(server)) < 0.05f ||
                       Vector2Length(slope(server)) > 0.5f))) {
      continue;
    }
    const float way = unit(random) < 0.5f ? 1.0f : -1.0f;
    ++walks;
    const auto sent = [](nanommo::Position at) {
      nanommo::protocol::Player player;
      nanommo::Put(player, at);
      return nanommo::PositionOf(player);
    };
    server = sent(server);
    nanommo::Prediction prediction;
    prediction.Correct(castle, server, 0, kTick);
    std::deque<nanommo::Position> late;
    std::deque<nanommo::Position> predicted;
    float turn = 6.28f * unit(random);
    uint32_t rounded = kLate;
    for (uint32_t tick = 1; tick <= 100; ++tick) {
      turn += 0.3f * (unit(random) - 0.5f);
      const Vector2 up = slope(server);
      if (on_stairs && Vector2Length(up) > 0.05f && Vector2Length(up) < 0.5f) {
        turn = std::atan2(way * up.x, way * up.y) + unit(random) - 0.5f;
      }
      const float x = std::sin(turn);
      const float z = std::cos(turn);
      prediction.Walk(castle, tick, x, z, true, kTick);
      predicted.push_back({.x = prediction.x(),
                           .z = prediction.z(),
                           .storey = prediction.storey()});
      const int before = server.storey;
      nanommo::WalkAlong(castle, server, x, z, true, kTick);
      nanommo::RoundOff(castle, server);
      climbed += server.storey != before ? 1 : 0;
      late.push_back(server);
      const float at_x = server.x.metres();
      const float at_z = server.z.metres();
      rounded = castle.storeys()->Near(at_x, at_z, at_x, at_z,
                                       nanommo::kRounded - 0.5f)
                    ? rounded + 1
                    : 0;
      if (rounded > kLate) {
        ++exact;
        ASSERT_EQ(predicted.back(), server)
            << walks << " at " << tick << " by " << predicted.back().x << ", "
            << predicted.back().z << " and " << server.x << ", " << server.z;
      }
      if (late.size() > kLate) {
        prediction.Correct(castle, sent(late.front()), tick - kLate, kTick);
        late.pop_front();
      }
    }
  }
  EXPECT_GT(climbed, 15);
  EXPECT_GT(exact, 60 * walks);
}

TEST(Prediction, SwimsDivesAndRisesWithTheServerOverARandomWalk) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  std::mt19937 random(11);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  constexpr std::size_t kLate = 5;
  int dived = 0;
  int waded = 0;
  for (const auto& [name, x, z] : {std::tuple{"Meadows", -53.0f, 20.0f},
                                   {"Meadows", -219.0f, 3.0f},
                                   {"Ashlands", 6.0f, 158.0f},
                                   {"Candlemere", 7.0f, -56.0f}}) {
    const int land = nanommo::LandNamed(name);
    const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                   nanommo::ShapeOf(world, land));
    const auto sent = [](nanommo::Position at) {
      nanommo::protocol::Player player;
      nanommo::Put(player, at);
      return nanommo::PositionOf(player);
    };
    for (int walk = 0; walk < 12; ++walk) {
      nanommo::Position server{.x = x, .z = z};
      ASSERT_TRUE(terrain.Swims(server));
      nanommo::Prediction prediction;
      prediction.Correct(terrain, server, 0, kTick);
      std::deque<nanommo::Position> late;
      float turn = 6.28f * unit(random);
      float rise = -1.0f;
      bool still = false;
      std::size_t rounded = kLate;
      for (uint32_t tick = 1; tick <= 200; ++tick) {
        turn += 0.4f * (unit(random) - 0.5f);
        if (tick % 25 == 0) {
          rise = std::round(3.0f * unit(random) - 1.5f);
          still = unit(random) < 0.2f;
        }
        const float to_x = still ? 0.0f : std::sin(turn);
        const float to_z = still ? 0.0f : std::cos(turn);
        prediction.Walk(terrain, tick, to_x, to_z, true, kTick, rise);
        nanommo::WalkAlong(terrain, server, to_x, to_z, true, kTick, nullptr,
                           {}, rise);
        nanommo::RoundOff(terrain, server);
        const float at_x = server.x.metres();
        const float at_z = server.z.metres();
        rounded = terrain.storeys() != nullptr &&
                          terrain.storeys()->Near(at_x, at_z, at_x, at_z,
                                                  nanommo::kRounded - 0.5f)
                      ? rounded + 1
                      : 0;
        const float rounding = rounded > kLate ? 0.0f : 0.02f;
        const auto near = [&](nanommo::Coordinate ours,
                              nanommo::Coordinate theirs) {
          ASSERT_NEAR(ours.metres(), theirs.metres(), rounding)
              << name << " at " << tick;
        };
        near(prediction.x(), server.x);
        near(prediction.z(), server.z);
        near(prediction.height(), server.height);
        dived += terrain.Dives(server) ? 1 : 0;
        waded += terrain.Swims(server) ? 0 : 1;
        late.push_back(server);
        if (late.size() > kLate) {
          prediction.Correct(terrain, sent(late.front()), tick - kLate, kTick);
          late.pop_front();
        }
      }
    }
  }
  EXPECT_GT(dived, 1000);
  EXPECT_GT(waded, 200);
}

TEST(Prediction, FloatsUpBetweenTheTicksWithoutKeys) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1 + nanommo::Lands()[0].seed,
                                 nanommo::ShapeOf(world, 0));
  nanommo::Prediction prediction;
  prediction.Correct(terrain, {.x = -53.0f, .z = 20.0f, .height = -1.0f}, 0,
                     kTick);
  EXPECT_FLOAT_EQ(prediction.shown_height(), -1.0f);
  prediction.Lead(terrain, 0.0f, 0.0f, false, kTick / 2.0f);
  EXPECT_NEAR(prediction.shown_height(),
              -1.0f + terrain.shape().liquid.buoyancy * kTick / 2.0f, 0.002f);
  prediction.Lead(terrain, 0.0f, 0.0f, false, kTick / 2.0f, -1.0f);
  EXPECT_NEAR(prediction.shown_height(),
              -1.0f - terrain.shape().liquid.dive * kTick / 2.0f, 0.002f);
}
