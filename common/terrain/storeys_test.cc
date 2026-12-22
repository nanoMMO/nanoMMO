#include "common/terrain/storeys.h"

#include <cmath>
#include <memory>
#include <numbers>
#include <optional>

#include "gtest/gtest.h"

#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

// A tower whose stair turns once round a drum from the ground to storey 1,
// with a landing east of the middle, and a room beside it on two storeys.
StoreyPlan Tower() {
  StoreyPlan plan;
  plan.floors.push_back({.storey = 0,
                         .round = true,
                         .inner = 1.0f,
                         .outer = 4.0f,
                         .from = 0.05f,
                         .sweep = 0.9f,
                         .hole = true});
  plan.floors.push_back({.storey = 1,
                         .round = true,
                         .inner = 1.0f,
                         .outer = 4.0f,
                         .from = 0.95f,
                         .sweep = 0.1f,
                         .low = 5.0f,
                         .high = 5.0f});
  plan.floors.push_back({.storey = 1,
                         .round = true,
                         .inner = 1.0f,
                         .outer = 4.0f,
                         .from = 0.05f,
                         .sweep = 0.9f,
                         .low = 0.0f,
                         .high = 5.0f,
                         .rise = Floor::Rise::kTurn});
  plan.floors.push_back({.storey = 1,
                         .x0 = 3.5f,
                         .z0 = -3.0f,
                         .x1 = 12.0f,
                         .z1 = 3.0f,
                         .low = 5.0f,
                         .high = 5.0f});
  plan.solids.push_back({.round = true, .outer = 1.0f, .high = 5.0f});
  plan.solids.push_back(
      {.x = 6.0f, .half_x = 0.2f, .half_z = 4.0f, .high = 9.0f});
  plan.doorways.push_back({.x = 6.0f,
                           .z = 1.0f,
                           .along_x = true,
                           .half = 0.9f,
                           .reach = 0.7f,
                           .sill = 5.0f,
                           .top = 7.6f});
  return plan;
}

TEST(Storeys, TurnOfGoesFromEastThroughSouthAsTheArcTangentDoes) {
  for (int degree = 0; degree < 360; ++degree) {
    const float angle =
        static_cast<float>(degree) * std::numbers::pi_v<float> / 180.0f;
    const float turn = TurnOf(7.0f * std::cos(angle), 7.0f * std::sin(angle));
    const float off = turn - static_cast<float>(degree) / 360.0f;
    EXPECT_NEAR(off - std::round(off), 0.0f, 2e-5f) << degree;
  }
}

TEST(Storeys, AStairThatTurnsLeadsUpToTheNextStoreyAndBack) {
  const Storeys storeys(Tower());
  Storeys::Footing at{.storey = 0, .height = 0.0f};
  const auto step = [&](float degrees) {
    const float angle = degrees * std::numbers::pi_v<float> / 180.0f;
    const std::optional<Storeys::Footing> next =
        storeys.Find(at.storey, at.height, 3.0f * std::cos(angle),
                     3.0f * std::sin(angle), 0.0f);
    ASSERT_TRUE(next) << degrees;
    EXPECT_LT(std::abs(next->height - at.height), 0.2f) << degrees;
    at = *next;
  };
  for (float degrees = 0.0f; degrees <= 360.0f; degrees += 4.0f) {
    step(degrees);
  }
  EXPECT_EQ(at.storey, 1);
  EXPECT_FLOAT_EQ(at.height, 5.0f);
  for (float degrees = 360.0f; degrees >= 0.0f; degrees -= 4.0f) {
    step(degrees);
  }
  EXPECT_EQ(at.storey, 0);
  EXPECT_FLOAT_EQ(at.height, 0.0f);
}

TEST(Storeys, AFloorAStoreyDownIsNoPlaceToStepTo) {
  const Storeys storeys(Tower());
  EXPECT_FALSE(storeys.Find(1, 5.0f, 5.0f, 3.5f, 0.0f));
  ASSERT_TRUE(storeys.Find(1, 5.0f, 5.0f, 2.5f, 0.0f));
  EXPECT_FALSE(storeys.Find(0, 0.0f, 0.0f, 3.0f, 0.0f));
}

TEST(Storeys, AWallStopsAWalkerButAtItsDoorway) {
  const Storeys storeys(Tower());
  EXPECT_TRUE(storeys.Blocked(6.0f, -1.0f, 5.0f));
  EXPECT_FALSE(storeys.Blocked(6.0f, 1.0f, 5.0f));
  EXPECT_TRUE(storeys.Blocked(6.0f, 1.0f, 0.0f));
  EXPECT_TRUE(storeys.Blocked(6.0f, 1.8f, 5.0f));
  EXPECT_FALSE(storeys.Blocked(6.0f, -1.0f, 9.0f));
}

TEST(Storeys, SightStopsAtAFloorAndAWallAndGoesThroughADoorway) {
  const Storeys storeys(Tower());
  EXPECT_FLOAT_EQ(storeys.Clear({5.0f, 6.3f, 1.0f}, {9.0f, 6.3f, 1.0f}, 0.0f),
                  1.0f);
  EXPECT_LT(storeys.Clear({5.0f, 6.3f, -1.0f}, {9.0f, 6.3f, -1.0f}, 0.0f),
            0.3f);
  EXPECT_LT(storeys.Clear({9.0f, 1.3f, 1.0f}, {9.0f, 6.3f, 1.0f}, 0.0f), 0.9f);
}

TEST(Storeys, ARoofIsOverheadUpToItsSlope) {
  StoreyPlan plan;
  plan.floors.push_back({.storey = 1, .x1 = 1.0f, .z1 = 1.0f, .low = 4.0f});
  plan.covers.push_back({.kind = Cover::Kind::kGableX,
                         .half_x = 10.0f,
                         .half_z = 4.0f,
                         .eaves = 6.0f,
                         .ridge = 12.0f});
  const Storeys storeys(plan);
  EXPECT_FLOAT_EQ(storeys.Top(0.5f, 0.0f).value_or(0.0f), 12.0f);
  EXPECT_FLOAT_EQ(storeys.Top(0.5f, 2.0f).value_or(0.0f), 9.0f);
  EXPECT_FALSE(storeys.Top(0.5f, 4.5f));
  EXPECT_LT(storeys.Clear({0.0f, 7.0f, 0.0f}, {0.0f, 20.0f, 0.0f}, 0.0f), 0.5f);
}

TEST(Storeys, TheGroundKeepsItsOwnWaysWithoutAPlan) {
  const Terrain board;
  const Position from{0.0f, 0.0f};
  EXPECT_EQ(board.Step(from, 1.0f, 0.0f), 0);
  EXPECT_FALSE(board.Step(from, 50.0f, 0.0f));
  EXPECT_TRUE(board.Meets(from, {1.0f, 0.0f}));
  EXPECT_FALSE(board.Walkable({0.0f, 0.0f, 1}));
}

}  // namespace
}  // namespace nanommo
