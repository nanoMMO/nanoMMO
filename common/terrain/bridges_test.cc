#include "common/terrain/bridges.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>

#include "gtest/gtest.h"

#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Bridge;
using nanommo::IslandShape;
using nanommo::Position;
using nanommo::Terrain;

IslandShape River(Bridge::Style style) {
  IslandShape shape;
  shape.wading = 0.4f;
  shape.relief.hills = 0.0f;
  shape.relief.peaks = 0.0f;
  shape.channels.push_back(
      {.narrowest = 3.0f,
       .widest = 3.0f,
       .banks = 6.0f,
       .route = {{.x = 0.0f, .z = -200.0f}, {.x = 0.0f, .z = 200.0f}}});
  shape.bridges.push_back({.from_x = -11.0f,
                           .from_z = 3.0f,
                           .to_x = 11.0f,
                           .to_z = 6.0f,
                           .style = style});
  return shape;
}

class Bridges : public testing::TestWithParam<Bridge::Style> {
 protected:
  const Terrain terrain_{5, River(GetParam())};
  const Bridge& bridge_ = terrain_.bridges().front();

  Position On(float along, float across, int storey) const {
    const auto [x, z] = bridge_.At(along, across);
    return {.x = x, .z = z, .storey = storey};
  }
};

TEST_P(Bridges, MeetTheGroundAtBothEnds) {
  for (const float across : {-1.2f, 0.0f, 1.2f}) {
    for (const float along : {0.0f, bridge_.length()}) {
      const auto [x, z] = bridge_.At(along, across);
      EXPECT_NEAR(terrain_.Height(x, z), bridge_.Height(along), 0.05f);
    }
  }
}

TEST_P(Bridges, LeaveTheRiverBedInFrontOfTheirEnds) {
  IslandShape shape = River(GetParam());
  shape.bridges.clear();
  const Terrain bare(5, shape);
  const float length = bridge_.length();
  for (const auto& [along, end] :
       {std::pair{4.0f, bridge_.from_height},
        std::pair{length - 4.0f, bridge_.to_height}}) {
    const auto [x, z] = bridge_.At(along, 0.0f);
    const float bed = bare.Height(x, z);
    ASSERT_GT(end - bed, 0.2f);
    EXPECT_LT(terrain_.Height(x, z) - bed, 0.5f * (end - bed));
  }
}

TEST_P(Bridges, RiseInTheMiddle) {
  const float middle = bridge_.length() / 2.0f;
  EXPECT_NEAR(bridge_.Height(middle),
              (bridge_.from_height + bridge_.to_height) / 2.0f + bridge_.rise,
              0.05f);
  EXPECT_LT(bridge_.Steepest(), 0.6f);
  EXPECT_FALSE(bridge_.piles.empty());
}

TEST_P(Bridges, AreWalkedOverWithoutAStep) {
  for (const bool back : {false, true}) {
    const float length = bridge_.length();
    Position at = On(back ? length + 2.0f : -2.0f, 0.3f, 0);
    float highest = terrain_.Height(at);
    for (float gone = -1.9f; gone < length + 2.0f; gone += 0.1f) {
      const auto [x, z] = bridge_.At(back ? length - gone : gone, 0.3f);
      const float before = terrain_.Height(at);
      const std::optional<int> storey = terrain_.Step(at, x, z);
      ASSERT_TRUE(storey) << gone;
      at = {.x = x, .z = z, .storey = *storey};
      EXPECT_LT(std::abs(terrain_.Height(at) - before), 0.12f) << gone;
      highest = std::max(highest, terrain_.Height(at));
    }
    EXPECT_EQ(at.storey, 0);
    EXPECT_NEAR(highest, bridge_.Height(length / 2.0f), 0.05f);
  }
}

TEST_P(Bridges, StopAWalkerAtTheRail) {
  const float middle = bridge_.length() / 2.0f;
  for (const float side : {-1.0f, 1.0f}) {
    Position at = On(middle, 0.0f, Bridge::kStorey);
    float across = 0.0f;
    for (; across < 3.0f; across += 0.1f) {
      const auto [x, z] = bridge_.At(middle, side * across);
      const std::optional<int> storey = terrain_.Step(at, x, z);
      if (!storey) {
        break;
      }
      at = {.x = x, .z = z, .storey = *storey};
    }
    EXPECT_EQ(at.storey, Bridge::kStorey);
    EXPECT_LT(across, bridge_.width / 2.0f);
    EXPECT_GT(across, 0.6f);
  }
}

TEST_P(Bridges, LeaveTheGroundClosedWhereADeckIsLow) {
  const auto [low_x, low_z] = bridge_.At(1.0f, 0.0f);
  EXPECT_FALSE(terrain_.Walkable(low_x, low_z));
  const auto [x, z] = bridge_.At(bridge_.length() / 2.0f, 0.0f);
  EXPECT_TRUE(terrain_.storeys()->GroundOpen(x, z));
}

TEST_P(Bridges, CarryAPathAcrossTheRiver) {
  nanommo::Paths paths(terrain_);
  Position at{.x = -30.0f, .z = 20.0f};
  const Position goal{.x = 30.0f, .z = -10.0f};
  const auto way = paths.Route(terrain_, at, goal);
  ASSERT_FALSE(way.empty());
  bool on_the_deck = false;
  for (const Position& next : way) {
    const float dx = next.x - at.x;
    const float dz = next.z - at.z;
    const int steps = static_cast<int>(std::hypot(dx, dz) / 0.1f) + 1;
    const Position start = at;
    for (int step = 1; step <= steps; ++step) {
      const float share = static_cast<float>(step) / static_cast<float>(steps);
      const nanommo::Coordinate x = start.x + dx * share;
      const nanommo::Coordinate z = start.z + dz * share;
      const std::optional<int> storey = terrain_.Step(at, x, z);
      ASSERT_TRUE(storey) << x << ", " << z;
      at = {.x = x, .z = z, .storey = *storey};
      on_the_deck |= at.storey == Bridge::kStorey;
    }
  }
  EXPECT_TRUE(on_the_deck);
  EXPECT_NEAR(at.x - goal.x, 0.0f, 0.01f);
}

TEST_P(Bridges, LetAWaderPassUnderneath) {
  IslandShape shallow = River(GetParam());
  shallow.channels.front().bed = -0.3f;
  const Terrain terrain(5, shallow);
  const Bridge& bridge = terrain.bridges().front();
  ASSERT_GE(bridge.piles.size(), 2u);
  const std::size_t middle = bridge.piles.size() / 2;
  const float along = (bridge.piles[middle - 1] + bridge.piles[middle]) / 2.0f;
  const auto place = [&](float across) {
    const auto [x, z] = bridge.At(along, across);
    return Position{.x = x, .z = z};
  };
  for (const float way : {-1.0f, 1.0f}) {
    Position at = place(-4.0f * way);
    for (float across = -3.9f; across < 4.0f; across += 0.1f) {
      const Position next = place(across * way);
      const std::optional<int> storey =
          terrain.Step(at, next.x.metres(), next.z.metres());
      ASSERT_EQ(storey, 0) << across;
      at = next;
    }
  }
}

TEST_P(Bridges, LetASwimmerPassUnderneath) {
  IslandShape deep = River(GetParam());
  deep.liquid.floats = 1.1f;
  const Terrain terrain(5, deep);
  const Bridge& bridge = terrain.bridges().front();
  int passed = 0;
  for (float along = 0.5f; along < bridge.length(); along += 0.5f) {
    const auto place = [&](float across) {
      const auto [x, z] = bridge.At(along, across);
      return Position{.x = x, .z = z};
    };
    if (!terrain.Swims(place(0.0f)) ||
        std::ranges::any_of(bridge.piles, [along](float pile) {
          return std::abs(pile - along) < 0.7f;
        })) {
      continue;
    }
    ++passed;
    Position at = place(-4.0f);
    for (float across = -3.9f; across < 4.0f; across += 0.1f) {
      const Position next = place(across);
      ASSERT_EQ(terrain.Step(at, next.x, next.z, Terrain::kAnyDepth), 0)
          << along << ", " << across;
      at = next;
    }
  }
  EXPECT_GT(passed, 3);
}

TEST_P(Bridges, KeepTreesAndRocksAway) {
  for (const nanommo::Tree& tree : terrain_.trees()) {
    EXPECT_GE(bridge_.Away(tree.x, tree.z, 4.0f), 2.0f);
  }
}

INSTANTIATE_TEST_SUITE_P(Styles, Bridges,
                         testing::Values(Bridge::Style::kArch,
                                         Bridge::Style::kRamps));

TEST(Bridge, ConvertsAlongAndAcrossBothWays) {
  const Bridge bridge{
      .from_x = 3.0f, .from_z = -2.0f, .to_x = 9.0f, .to_z = 6.0f};
  EXPECT_FLOAT_EQ(bridge.length(), 10.0f);
  const auto [x, z] = bridge.At(4.0f, 1.5f);
  const auto [along, across] = bridge.Along(x, z);
  EXPECT_NEAR(along, 4.0f, 1e-4f);
  EXPECT_NEAR(across, 1.5f, 1e-4f);
  EXPECT_NEAR(bridge.Away(x, z, 0.0f), 1.5f - bridge.width / 2.0f, 1e-4f);
}

}  // namespace
