#include "common/terrain/storeys.h"

#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <optional>
#include <vector>

#include "gtest/gtest.h"

#include "common/terrain/height_field.h"
#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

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
  const Storeys storeys({Tower()});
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
  const Storeys storeys({Tower()});
  EXPECT_FALSE(storeys.Find(1, 5.0f, 5.0f, 3.5f, 0.0f));
  ASSERT_TRUE(storeys.Find(1, 5.0f, 5.0f, 2.5f, 0.0f));
  EXPECT_FALSE(storeys.Find(0, 0.0f, 0.0f, 3.0f, 0.0f));
}

TEST(Storeys, AWallStopsAWalkerButAtItsDoorway) {
  const Storeys storeys({Tower()});
  EXPECT_TRUE(storeys.Blocked(6.0f, -1.0f, 5.0f));
  EXPECT_FALSE(storeys.Blocked(6.0f, 1.0f, 5.0f));
  EXPECT_TRUE(storeys.Blocked(6.0f, 1.0f, 0.0f));
  EXPECT_TRUE(storeys.Blocked(6.0f, 1.8f, 5.0f));
  EXPECT_FALSE(storeys.Blocked(6.0f, -1.0f, 9.0f));
}

TEST(Storeys, SightStopsAtAFloorAndAWallAndGoesThroughADoorway) {
  const Storeys storeys({Tower()});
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
  const Storeys storeys({plan});
  EXPECT_FLOAT_EQ(storeys.Top(0.5f, 0.0f, 0.0f).value_or(0.0f), 12.0f);
  EXPECT_FLOAT_EQ(storeys.Top(0.5f, 2.0f, 0.0f).value_or(0.0f), 9.0f);
  EXPECT_FALSE(storeys.Top(0.5f, 4.5f, 0.0f));
  EXPECT_LT(storeys.Clear({0.0f, 7.0f, 0.0f}, {0.0f, 20.0f, 0.0f}, 0.0f), 0.5f);
}

StoreyPlan Deck() {
  // 20 m to the south-east, 3 m wide.
  constexpr float kSide = 0.6f;
  constexpr float kDown = 0.8f;
  const auto at = [](float along, float across) {
    return std::array<float, 2>{kSide * along - kDown * across,
                                kDown * along + kSide * across};
  };
  StoreyPlan plan;
  const auto [x1, z1] = at(20.0f, 0.0f);
  plan.floors.push_back({.storey = 1,
                         .x1 = x1,
                         .z1 = z1,
                         .rise = Floor::Rise::kAlong,
                         .outline = {at(0.0f, -1.5f), at(20.0f, -1.5f),
                                     at(20.0f, 1.5f), at(0.0f, 1.5f)},
                         .profile = {1.0f, 3.0f, 3.0f, 1.0f}});
  const auto [x, z] = at(10.0f, 1.5f);
  plan.solids.push_back({.x = x,
                         .z = z,
                         .half_x = 10.0f,
                         .half_z = 0.05f,
                         .low = 1.0f,
                         .high = 4.0f,
                         .open = true,
                         .along = {kSide, kDown}});
  return plan;
}

TEST(Storeys, AnOutlineHasASlopeInAnyDirection) {
  const Storeys storeys({Deck()});
  const auto at = [&](float along, float across) {
    return storeys.Height(1, 0.6f * along - 0.8f * across,
                          0.8f * along + 0.6f * across);
  };
  EXPECT_NEAR(at(0.0f, 0.0f).value_or(0.0f), 1.0f, 0.01f);
  EXPECT_NEAR(at(10.0f / 3.0f, 1.4f).value_or(0.0f), 2.0f, 1e-4f);
  EXPECT_NEAR(at(10.0f, -1.4f).value_or(0.0f), 3.0f, 1e-4f);
  EXPECT_NEAR(at(50.0f / 3.0f, 0.3f).value_or(0.0f), 2.0f, 1e-4f);
  EXPECT_FALSE(at(10.0f, 1.6f));
  EXPECT_FALSE(at(-0.1f, 0.0f));
  EXPECT_FALSE(at(20.1f, 0.0f));
}

TEST(Storeys, ARailRunsInAnyDirection) {
  const Storeys storeys({Deck()});
  const auto blocked = [&](float along, float across) {
    return storeys.Blocked(0.6f * along - 0.8f * across,
                           0.8f * along + 0.6f * across, 3.0f);
  };
  EXPECT_FALSE(blocked(10.0f, 1.0f));
  EXPECT_TRUE(blocked(10.0f, 1.1f));
  EXPECT_TRUE(blocked(2.0f, 1.8f));
  EXPECT_FALSE(blocked(10.0f, 2.0f));
  EXPECT_FALSE(blocked(-0.5f, 1.5f));
}

TEST(Storeys, SitesStackAndTheGroundBetweenThemIsOutside) {
  StoreyPlan island;
  island.floors.push_back({.storey = 5,
                           .x0 = -5.0f,
                           .z0 = -5.0f,
                           .x1 = 5.0f,
                           .z1 = 5.0f,
                           .low = 60.0f});
  StoreyPlan far;
  far.floors.push_back(
      {.storey = 1, .x0 = 100.0f, .x1 = 110.0f, .z1 = 9.0f, .low = 4.0f});
  const Storeys storeys({Deck(), island, far});
  EXPECT_EQ(storeys.storeys(), (std::vector<int>{1, 5}));
  EXPECT_NEAR(storeys.Height(1, 0.6f, 0.8f).value_or(0.0f), 1.3f, 0.01f);
  EXPECT_EQ(storeys.Height(5, 0.6f, 0.8f), 60.0f);
  EXPECT_EQ(storeys.Under(70.0f, 0.6f, 0.8f, 0.0f).storey, 5);
  EXPECT_EQ(storeys.Under(50.0f, 0.6f, 0.8f, 0.0f).storey, 1);
  EXPECT_LT(storeys.Clear({4.0f, 50.0f, -4.0f}, {4.0f, 70.0f, -4.0f}, 0.0f),
            0.51f);
  EXPECT_EQ(storeys.Height(1, 105.0f, 5.0f), 4.0f);
  EXPECT_TRUE(storeys.Has(105.0f, 5.0f));
  EXPECT_FALSE(storeys.Has(60.0f, 5.0f));
  EXPECT_FALSE(storeys.Near(40.0f, 0.0f, 60.0f, 5.0f, 10.0f));
  EXPECT_TRUE(storeys.Near(40.0f, 0.0f, 60.0f, 5.0f, 40.0f));
  EXPECT_TRUE(storeys.Near(-90.0f, 3.0f, 200.0f, 3.0f, 0.0f));
}

TEST(Storeys, AHeightFieldIsAFloorWithinItsEdge) {
  StoreyPlan plan;
  plan.floors.push_back(
      {.storey = 2,
       .field = std::make_shared<const HeightField>(
           HeightField{.x0 = -2.0f,
                       .z0 = -2.0f,
                       .cell = 2.0f,
                       .across = 3,
                       .down = 3,
                       .heights = {9, 9, 9, 9, 10, 9, 9, 9, 9},
                       .outs = {1, 1, 1, 1, -1, 1, 1, 1, 1}})});
  const Storeys storeys({plan});
  ASSERT_TRUE(storeys.Height(2, 0.0f, 0.0f));
  EXPECT_FLOAT_EQ(*storeys.Height(2, 0.0f, 0.0f), 10.0f);
  ASSERT_TRUE(storeys.Height(2, 0.5f, 0.0f));
  EXPECT_FLOAT_EQ(*storeys.Height(2, 0.5f, 0.0f), 9.75f);
  EXPECT_FALSE(storeys.Height(2, 1.2f, 0.0f));
  EXPECT_FALSE(storeys.Height(1, 0.0f, 0.0f));
}

TEST(Storeys, ARoofFarAboveIsNoShelter) {
  StoreyPlan plan;
  plan.covers.push_back({.half_x = 5.0f, .half_z = 5.0f, .eaves = 50.0f});
  plan.floors.push_back({.storey = 1,
                         .x0 = -5.0f,
                         .z0 = -5.0f,
                         .x1 = 5.0f,
                         .z1 = 5.0f,
                         .low = 8.0f});
  const Storeys storeys({plan});
  EXPECT_FLOAT_EQ(storeys.Top(0.0f, 0.0f, 0.0f).value_or(0.0f), 8.0f);
  EXPECT_FLOAT_EQ(storeys.Top(0.0f, 0.0f, 30.0f).value_or(0.0f), 50.0f);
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
