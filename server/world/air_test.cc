#include "server/world/air.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/bridges.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace nanommo {
namespace {

constexpr float kTick = 0.05f;

const Terrain& Named(const std::string& name) {
  static auto* const kLands = new std::map<std::string, Terrain>();
  if (const auto found = kLands->find(name); found != kLands->end()) {
    return found->second;
  }
  const int land = LandNamed(name);
  return kLands
      ->emplace(name, Terrain(1 + Lands()[land].seed,
                              ShapeOf(*ReadWorld(NANOMMO_CONTENT), land)))
      .first->second;
}

class Jumper {
 public:
  Jumper(const Terrain& terrain, Position at) : terrain_(terrain), at_(at) {}

  void Tick(float x, float z, bool jump, bool run = true) {
    if (jump && !held_) {
      ++jumps_;
    }
    held_ = jump;
    Move(terrain_, at_, air_,
         {.x = x, .z = z, .run = run, .jumps = jumps_, .jump = jump}, kTick);
  }

  float Jump(float x, float z, int held) {
    float top = 0.0f;
    int tick = 0;
    do {
      Tick(x, z, tick < held);
      top = std::max(top, at_.height.metres());
      ++tick;
    } while (flying() && tick < 100);
    seconds_ = static_cast<float>(tick) * kTick;
    return top;
  }

  bool flying() const { return InTheAir(terrain_, at_, air_); }
  float seconds() const { return seconds_; }
  Position& at() { return at_; }
  Air& air() { return air_; }

 private:
  const Terrain& terrain_;
  Position at_;
  Air air_;
  uint32_t jumps_ = 0;
  bool held_ = false;
  float seconds_ = 0.0f;
};

const Footprint& Low(const Terrain& terrain, float top) {
  return *std::ranges::find_if(terrain.footprints(),
                               [top](const Footprint& footprint) {
                                 return std::abs(footprint.top - top) < 0.01f;
                               });
}

bool InsideClosed(const Terrain& terrain, Position at) {
  const float x = at.x.metres();
  const float z = at.z.metres();
  return terrain.InTheWall(x, z) ||
         std::ranges::any_of(
             terrain.footprints(), [&](const Footprint& footprint) {
               const float dx = x - footprint.x;
               const float dz = z - footprint.z;
               const float across = std::abs(dx * std::cos(footprint.yaw) +
                                             dz * std::sin(footprint.yaw));
               const float ahead = std::abs(dx * std::sin(footprint.yaw) -
                                            dz * std::cos(footprint.yaw));
               const bool room = footprint.hollow && at.storey != 0;
               return !footprint.carries && !room &&
                      (footprint.round ? std::hypot(dx, dz) < footprint.half_x
                                       : across < footprint.half_x &&
                                             ahead < footprint.half_z);
             });
}

TEST(Air, AHeldKeyJumpsHigherThanATap) {
  const Terrain& meadows = Named("Meadows");
  Jumper held(meadows, {.x = 0.0f, .z = 0.0f});
  Jumper tapped(meadows, {.x = 0.0f, .z = 0.0f});
  const float high = held.Jump(0.0f, 0.0f, 100);
  const float low = tapped.Jump(0.0f, 0.0f, 1);
  EXPECT_NEAR(high, meadows.shape().jump.height, 0.03f);
  EXPECT_GT(low, 0.3f);
  EXPECT_LT(low, 0.7f * high);
  EXPECT_NEAR(held.seconds(), 0.7f, 0.06f);
  EXPECT_EQ(held.at().height, Coordinate());
  EXPECT_EQ(held.air().climb, 0.0f);
}

TEST(Air, AHeldKeyJumpsOnce) {
  Jumper jumper(Named("Meadows"), {.x = 0.0f, .z = 0.0f});
  jumper.Jump(0.0f, 0.0f, 100);
  for (int tick = 0; tick < 10; ++tick) {
    jumper.Tick(0.0f, 0.0f, true);
    EXPECT_EQ(jumper.at().height, Coordinate());
  }
}

TEST(Air, CarriesTheMomentumOfARun) {
  Jumper jumper(Named("Meadows"), {.x = 0.0f, .z = 0.0f});
  jumper.Jump(1.0f, 0.0f, 100);
  EXPECT_NEAR(jumper.at().x.metres(), kRunSpeed * jumper.seconds(), 0.05f);
  Jumper let_go(Named("Meadows"), {.x = 0.0f, .z = 0.0f});
  let_go.Tick(1.0f, 0.0f, true);
  let_go.Jump(0.0f, 0.0f, 100);
  EXPECT_GT(let_go.at().x.metres(), 1.2f);
  EXPECT_LT(let_go.at().x.metres(), jumper.at().x.metres());
  Jumper turned(Named("Meadows"), {.x = 0.0f, .z = 0.0f});
  turned.Tick(1.0f, 0.0f, true);
  turned.Jump(-1.0f, 0.0f, 100);
  EXPECT_LT(turned.at().x.metres(), let_go.at().x.metres());
}

TEST(Air, APressJustBeforeTheLandingJumpsAgain) {
  for (const int early : {1, 2, 5}) {
    Jumper jumper(Named("Meadows"), {.x = 0.0f, .z = 0.0f});
    jumper.Jump(0.0f, 0.0f, 100);
    const int length = static_cast<int>(std::lround(jumper.seconds() / kTick));
    Jumper again(Named("Meadows"), {.x = 0.0f, .z = 0.0f});
    for (int tick = 0; tick < length; ++tick) {
      again.Tick(0.0f, 0.0f, tick < 7 || tick >= length - early);
    }
    again.Tick(0.0f, 0.0f, true);
    EXPECT_EQ(again.at().height > Coordinate(0.1f), early <= 2) << early;
  }
}

TEST(Air, LandsOnACrateAndStepsOffIt) {
  const Terrain& meadows = Named("Meadows");
  const Footprint& crates = Low(meadows, 0.4f);
  std::optional<Position> from;
  float to_x = 0.0f;
  float to_z = 0.0f;
  for (int k = 0; k < 16 && !from; ++k) {
    const float turn = std::numbers::pi_v<float> * static_cast<float>(k) / 8.0f;
    const Position at{.x = crates.x + 1.6f * std::cos(turn),
                      .z = crates.z + 1.6f * std::sin(turn)};
    if (meadows.Walkable(at)) {
      from = at;
      to_x = -std::cos(turn);
      to_z = -std::sin(turn);
    }
  }
  ASSERT_TRUE(from.has_value());
  Jumper walker(meadows, *from);
  for (int tick = 0; tick < 20; ++tick) {
    walker.Tick(to_x, to_z, false);
  }
  EXPECT_EQ(walker.at().height, Coordinate());
  EXPECT_GT(std::hypot(walker.at().x.metres() - crates.x,
                       walker.at().z.metres() - crates.z),
            crates.half_x);

  Jumper jumper(meadows, *from);
  bool landed = false;
  for (int tick = 0; tick < 14; ++tick) {
    const bool near = std::hypot(jumper.at().x.metres() - crates.x,
                                 jumper.at().z.metres() - crates.z) < 0.3f;
    jumper.Tick(near ? 0.0f : to_x, near ? 0.0f : to_z, true, false);
    landed = landed || (tick > 5 && !jumper.flying() &&
                        jumper.at().height > Coordinate(0.3f));
  }
  EXPECT_TRUE(landed);
  EXPECT_GT(jumper.at().height, Coordinate(0.35f));
  EXPECT_LT(jumper.at().height, Coordinate(0.8f));
  EXPECT_FALSE(meadows.Walkable(jumper.at()));
  bool late = false;
  for (int tick = 0; tick < 40 && Terrain::Aloft(jumper.at()); ++tick) {
    jumper.Tick(-to_x, -to_z, false);
    late = late || (jumper.flying() && jumper.air().late > 0.0f);
  }
  EXPECT_TRUE(late);
  EXPECT_EQ(jumper.at().height, Coordinate());
  EXPECT_TRUE(meadows.Walkable(jumper.at()));
}

TEST(Air, APressJustAfterAnEdgeStillJumps) {
  const Terrain& meadows = Named("Meadows");
  const Footprint& barrels = Low(meadows, 0.8f);
  for (const int wait : {1, 4}) {
    Position on{.x = barrels.x, .z = barrels.z};
    on.height = barrels.top + 0.05f;
    Jumper jumper(meadows, *meadows.Placed(on));
    ASSERT_TRUE(Terrain::Aloft(jumper.at()));
    int tick = 0;
    while (!jumper.flying() && ++tick < 40) {
      jumper.Tick(0.0f, 1.0f, false);
    }
    ASSERT_LT(tick, 40);
    for (int later = 1; later < wait; ++later) {
      jumper.Tick(0.0f, 1.0f, false);
    }
    const Coordinate before = jumper.at().height;
    jumper.Tick(0.0f, 1.0f, true);
    EXPECT_EQ(jumper.at().height > before, wait == 1);
  }
}

TEST(Air, PartsOfATickLieOnItsCurve) {
  const Terrain& meadows = Named("Meadows");
  Jumper jumper(meadows, {.x = 0.0f, .z = 0.0f});
  for (int tick = 0; tick < 13; ++tick) {
    const Position before = jumper.at();
    const Air air = jumper.air();
    const Keys keys{.x = 1.0f, .run = true, .jumps = 1, .jump = tick < 9};
    jumper.Tick(keys.x, keys.z, keys.jump);
    Position last = before;
    for (const float share : {0.2f, 0.4f, 0.5f, 0.6f, 0.8f, 1.0f}) {
      Position part = before;
      Air then = air;
      Move(meadows, part, then, keys, share * kTick);
      EXPECT_GE(part.x, last.x);
      last = part;
      if (share == 1.0f) {
        EXPECT_EQ(part, jumper.at());
      }
    }
    Position half = before;
    Air then = air;
    Move(meadows, half, then, keys, kTick / 2.0f);
    Move(meadows, half, then, keys, kTick / 2.0f);
    if (!jumper.flying()) {
      break;
    }
    EXPECT_NEAR(half.height - jumper.at().height, 0.0f, 0.003f) << tick;
    EXPECT_NEAR(half.x - jumper.at().x, 0.0f, 0.003f) << tick;
  }
}

TEST(Air, FallsIntoDeepWaterAndStaysThereWithTheKeyHeld) {
  const Terrain& meadows = Named("Meadows");
  const Position river{.x = -53.0f, .z = 20.0f};
  ASSERT_TRUE(meadows.Swims(river));
  Position over = river;
  over.height = 3.0f;
  EXPECT_FALSE(meadows.Swims(over));
  Jumper jumper(meadows, over);
  for (int tick = 0; tick < 30; ++tick) {
    jumper.Tick(0.0f, 0.0f, tick > 2);
  }
  EXPECT_TRUE(meadows.Swims(jumper.at()));
  EXPECT_EQ(jumper.at().height, Coordinate());
  EXPECT_EQ(jumper.air().climb, 0.0f);
}

TEST(Air, DivesAfterALongFallIntoDeepWater) {
  const Terrain& meadows = Named("Meadows");
  Position over{.x = 0.0f, .z = 0.0f};
  while (meadows.Height(over) > Terrain::kSeaLevel - 6.0f) {
    over.x += 1.0f;
    ASSERT_LT(over.x.metres(), meadows.edge());
  }
  over.height = 60.0f;
  Jumper jumper(meadows, over);
  float deepest = 0.0f;
  int under = 0;
  for (int tick = 0; tick < 400; ++tick) {
    jumper.Tick(0.0f, 0.0f, false);
    deepest = std::min(deepest, jumper.at().height.metres());
    under += meadows.Dives(jumper.at()) ? 1 : 0;
  }
  EXPECT_LT(deepest, -1.0f);
  EXPECT_GT(deepest, -3.5f);
  EXPECT_GT(under, 20);
  EXPECT_EQ(jumper.at().height, Coordinate());
  EXPECT_EQ(jumper.air().climb, 0.0f);
}

TEST(Air, ARunPastTheEdgeOfAFloatingIslandFallsToTheGround) {
  IslandShape shape;
  shape.jump = Named("Meadows").shape().jump;
  shape.liquid = Named("Meadows").shape().liquid;
  shape.sky_islands = {{.x = 30.0f,
                        .z = 20.0f,
                        .height = 80.0f,
                        .across = 40.0f,
                        .deep = 20.0f,
                        .ragged = 0.2f,
                        .hills = 3.0f,
                        .seed = 4}};
  const Terrain land(1, shape);
  constexpr int kWays = 16;
  for (int way = 0; way < kWays; ++way) {
    const float angle =
        2.0f * std::numbers::pi_v<float> * static_cast<float>(way) / kWays;
    const float x = std::cos(angle);
    const float z = std::sin(angle);
    Jumper walker(land,
                  {.x = 30.0f, .z = 20.0f, .storey = SkyIslands::kStorey});
    int ticks = 0;
    while (walker.at().storey == SkyIslands::kStorey && ticks < 200) {
      EXPECT_FALSE(walker.flying()) << way;
      walker.Tick(x, z, false);
      ++ticks;
    }
    ASSERT_LT(ticks, 200) << way;
    const Position off = walker.at();
    EXPECT_NEAR(land.sky()->Out(0, off.x.metres(), off.z.metres()), 0.0f, 0.3f);
    float level = land.Level(off);
    EXPECT_GT(level, 70.0f);
    ticks = 0;
    while (walker.flying() && ticks < 200) {
      walker.Tick(0.0f, 0.0f, false);
      EXPECT_LE(land.Level(walker.at()), level);
      level = land.Level(walker.at());
      ++ticks;
    }
    EXPECT_NEAR(static_cast<float>(ticks) * kTick, 4.8f, 0.8f) << way;
    EXPECT_EQ(walker.at().storey, 0);
    EXPECT_LE(walker.at().height, Coordinate());
  }
}

TEST(Air, AWalkAlongTheTopOfAFloatingIslandStaysOnFoot) {
  const Terrain& meadows = Named("Meadows");
  const SkyIsland& island = meadows.sky()->islands().front();
  Jumper walker(meadows,
                {.x = island.x, .z = island.z, .storey = SkyIslands::kStorey});
  for (int tick = 0; tick < 200; ++tick) {
    const float angle = 0.05f * static_cast<float>(tick);
    walker.Tick(std::cos(angle), std::sin(angle), false);
    ASSERT_EQ(walker.at().storey, SkyIslands::kStorey) << tick;
    ASSERT_EQ(walker.at().height, Coordinate()) << tick;
  }
  EXPECT_GT(walker.Jump(0.0f, 0.0f, 100), 1.0f);
  EXPECT_EQ(walker.at().storey, SkyIslands::kStorey);
}

TEST(Air, StaysLowUnderACeilingAndInADoorway) {
  Floor ground{.storey = 1, .x0 = -4.0f, .z0 = -4.0f, .x1 = 4.0f, .z1 = 4.0f};
  Floor above = ground;
  above.storey = 2;
  above.low = above.high = 2.6f;
  StoreyPlan plan;
  plan.floors = {ground, above};
  plan.solids = {
      {.x = 2.0f, .half_x = 0.1f, .half_z = 4.0f, .low = -1.0f, .high = 2.6f}};
  plan.doorways = {
      {.x = 2.0f, .along_x = true, .half = 0.8f, .reach = 0.6f, .top = 2.1f}};
  const Storeys storeys({plan});
  const auto room = [&storeys](float x, float z, float level) {
    return storeys.RoomAt(1, level, x, z, -5.0f, false);
  };
  ASSERT_TRUE(room(0.0f, 0.0f, 0.0f).has_value());
  EXPECT_NEAR(room(0.0f, 0.0f, 0.0f)->over, 0.45f, 0.01f);
  EXPECT_NEAR(room(2.0f, 0.0f, 0.0f)->over, 0.3f, 0.01f);
  EXPECT_FALSE(room(2.0f, 0.0f, 0.4f).has_value());
  EXPECT_FALSE(room(2.0f, 2.0f, 0.0f).has_value());
}

TEST(Air, LandsOnFloorsAndRailsAndFallsPastThem) {
  Floor deck{.storey = 1, .x0 = -2.0f, .z0 = -8.0f, .x1 = 2.0f, .z1 = 8.0f};
  deck.low = deck.high = 0.9f;
  StoreyPlan plan;
  plan.floors = {deck};
  plan.solids = {{.x = 1.9f,
                  .half_x = 0.1f,
                  .half_z = 8.0f,
                  .low = 0.0f,
                  .high = 1.9f,
                  .open = true}};
  const Storeys storeys({plan});
  const auto room = [&storeys](float x, float level) {
    return storeys.RoomAt(0, level, x, 0.0f, 0.0f, false);
  };
  EXPECT_EQ(room(3.0f, 1.0f)->storey, 0);
  EXPECT_FALSE(room(-1.0f, 0.0f).has_value() && room(-1.0f, 0.0f)->storey == 1);
  EXPECT_EQ(room(-1.0f, 0.85f)->storey, 1);
  EXPECT_FLOAT_EQ(room(-1.0f, 0.85f)->under, 0.9f);
  EXPECT_FALSE(room(1.8f, 1.0f).has_value());
  EXPECT_FLOAT_EQ(room(1.8f, 1.85f)->under, 1.9f);
  EXPECT_FLOAT_EQ(room(1.8f, 1.85f)->rest, 0.9f);
  EXPECT_FLOAT_EQ(room(2.3f, 1.85f)->rest, 0.0f);
  EXPECT_GT(room(2.3f, 1.85f)->off_x, 0.9f);
}

TEST(Air, LandsOnTheRimOfAFountainAndStaysOutOfItsWater) {
  const Terrain& meadows = Named("Meadows");
  const Footprint& rim = Low(meadows, 0.5f);
  ASSERT_TRUE(rim.round);
  int landed = 0;
  for (int k = 0; k < 16; ++k) {
    const float turn = std::numbers::pi_v<float> * static_cast<float>(k) / 8.0f;
    const float x = std::cos(turn);
    const float z = std::sin(turn);
    const float out = rim.half_x + 1.0f;
    const Position at{.x = rim.x + out * x, .z = rim.z + out * z};
    if (!meadows.Walkable(at)) {
      continue;
    }
    Jumper jumper(meadows, at);
    jumper.Jump(-x, -z, 100);
    for (int tick = 0; tick < 20; ++tick) {
      jumper.Tick(-x, -z, false);
    }
    EXPECT_GT(std::hypot(jumper.at().x.metres() - rim.x,
                         jumper.at().z.metres() - rim.z),
              rim.half_x - 0.5f);
    landed += Terrain::Aloft(jumper.at()) && !jumper.flying() ? 1 : 0;
  }
  EXPECT_GT(landed, 8);
}

TEST(Air, LandsOnTheDeckOfABridgeAndFallsOverItsRail) {
  const Terrain& meadows = Named("Meadows");
  ASSERT_FALSE(meadows.bridges().empty());
  for (const Bridge& bridge : meadows.bridges()) {
    const float middle = bridge.length() / 2.0f;
    const auto [x, z] = bridge.At(middle, 0.0f);
    const auto [ahead_x, ahead_z] = bridge.At(middle + 1.0f, 0.0f);
    const auto [side_x, side_z] = bridge.At(middle, 1.0f);
    const Position deck{.x = x, .z = z, .storey = Bridge::kStorey};
    ASSERT_TRUE(meadows.Walkable(deck));

    Jumper standing(meadows, deck);
    EXPECT_NEAR(standing.Jump(0.0f, 0.0f, 100), meadows.shape().jump.height,
                0.05f);
    EXPECT_EQ(standing.at().storey, Bridge::kStorey);
    EXPECT_EQ(standing.at().height, Coordinate());

    Jumper running(meadows, deck);
    running.Jump(ahead_x - x, ahead_z - z, 100);
    EXPECT_EQ(running.at().storey, Bridge::kStorey);
    EXPECT_EQ(running.at().height, Coordinate());
    EXPECT_TRUE(meadows.Walkable(running.at()));
    EXPECT_GT(
        bridge.Along(running.at().x.metres(), running.at().z.metres()).first,
        middle + 1.5f);

    Jumper over(meadows, deck);
    const auto on_the_rail = [&] { return Terrain::Aloft(over.at()); };
    for (int jump = 0; jump < 6 && (over.at().storey != 0 || on_the_rail());
         ++jump) {
      over.Jump(side_x - x, side_z - z, 100);
    }
    EXPECT_EQ(over.at().storey, 0);
    EXPECT_FALSE(on_the_rail());
    EXPECT_FALSE(over.flying());
    EXPECT_TRUE(meadows.Walkable(over.at()) || meadows.Swims(over.at()) ||
                meadows.Depth(over.at()) > 0.0f);
  }
}

class ClosedTops : public testing::TestWithParam<std::string> {};

TEST_P(ClosedTops, LetAFallingBodySlideToTheGround) {
  const Terrain& terrain = Named(GetParam());
  std::vector<Position> over;
  const auto add = [&over](float x, float z) {
    over.push_back({.x = x, .z = z});
  };
  for (const Footprint& footprint : terrain.footprints()) {
    if (!footprint.carries) {
      add(footprint.x, footprint.z);
      add(footprint.x + footprint.half_x / 2.0f, footprint.z);
    }
  }
  // All trees of a land with few, as the desert of the Ashlands.
  const std::size_t step = terrain.trees().size() > 700 ? 7 : 1;
  for (std::size_t k = 0; k < terrain.trees().size(); k += step) {
    add(terrain.trees()[k].x, terrain.trees()[k].z);
  }
  for (const Terminal& terminal : terrain.shape().terminals) {
    add(terminal.x, terminal.z);
  }
  for (int k = 0; terrain.town() > 0.0f && k < 200; ++k) {
    const float turn =
        std::numbers::pi_v<float> * static_cast<float>(k) / 100.0f;
    const float x = std::cos(turn);
    const float z = std::sin(turn);
    if (const float edge = terrain.TownEdge(x, z);
        terrain.InTheWall(edge * x, edge * z)) {
      add(edge * x, edge * z);
    }
  }
  ASSERT_GT(over.size(), 50u);
  std::mt19937 random(3);
  std::uniform_real_distribution<float> way(-6.0f, 6.0f);
  int slid = 0;
  int put = 0;
  for (Position at : over) {
    at.height = 80.0f;
    Air air{.drift_x = way(random), .drift_z = way(random)};
    const Position start = at;
    int tick = 0;
    bool sliding = false;
    while (InTheAir(terrain, at, air) && tick < 400) {
      const float level = terrain.Level(at);
      Move(terrain, at, air, {}, kTick);
      const auto room =
          terrain.RoomAt(at.storey, at.x, at.z, terrain.Level(at));
      ASSERT_TRUE(room) << start.x << " " << start.z;
      sliding = sliding || !room->carries;
      put += level - terrain.Level(at) > 1.1f ? 1 : 0;
      ++tick;
    }
    EXPECT_LT(tick, 400) << start.x << " " << start.z;
    slid += sliding ? 1 : 0;
    EXPECT_TRUE(Terrain::Aloft(at) || terrain.Walkable(at) ||
                terrain.Swims(at) || terrain.Depth(at) > 0.0f)
        << start.x << " " << start.z;
  }
  EXPECT_GT(slid, 50);
  EXPECT_LE(put, static_cast<int>(over.size()) / 50);
}

INSTANTIATE_TEST_SUITE_P(Lands, ClosedTops,
                         testing::Values("Meadows", "Ashlands"));

constexpr Pace kWinged = {
    .walk = 1.8f,
    .run = 5.4f,
    .leap = 0.85f,
    .wings = {.ahead = 9.0f, .climb = 4.0f, .sink = 6.0f}};

class Flyer {
 public:
  Flyer(const Terrain& terrain, Position at) : terrain_(terrain), at_(at) {}

  void Tick(float x, float z, float rise, const Pace& pace = kWinged) {
    if (rise > 0.0f && !held_) {
      ++jumps_;
    }
    held_ = rise > 0.0f;
    Move(terrain_, at_, air_,
         {.x = x,
          .z = z,
          .run = true,
          .rise = rise,
          .jumps = jumps_,
          .jump = held_},
         kTick, nullptr, pace);
  }

  void For(int ticks, float x, float z, float rise) {
    for (int tick = 0; tick < ticks; ++tick) {
      Tick(x, z, rise);
    }
  }

  float level() const { return terrain_.Level(at_); }
  float over() const {
    return level() - terrain_.Rest({.x = at_.x, .z = at_.z});
  }
  bool flying() const { return InTheAir(terrain_, at_, air_); }
  Position& at() { return at_; }
  Air& air() { return air_; }

 private:
  const Terrain& terrain_;
  Position at_;
  Air air_;
  uint32_t jumps_ = 0;
  bool held_ = false;
};

const Terrain& Plain(float ceiling) {
  static auto* const kLands = new std::map<float, Terrain>();
  if (const auto found = kLands->find(ceiling); found != kLands->end()) {
    return found->second;
  }
  IslandShape shape = PlainShape(*ReadWorld(NANOMMO_CONTENT));
  shape.flight.ceiling = ceiling;
  return kLands->emplace(ceiling, Terrain(1, shape)).first->second;
}

TEST(Wings, OpenAtTheTopOfAJumpWithTheKeyHeld) {
  const Terrain& terrain = Plain(80.0f);
  Flyer tapped(terrain, {});
  tapped.For(3, 0.0f, 0.0f, 1.0f);
  tapped.For(17, 0.0f, 0.0f, 0.0f);
  EXPECT_FALSE(tapped.flying());
  Flyer held(terrain, {});
  held.For(5, 0.0f, 0.0f, 1.0f);
  EXPECT_FALSE(held.air().wings);
  held.For(35, 0.0f, 0.0f, 1.0f);
  EXPECT_TRUE(held.air().wings);
  EXPECT_NEAR(held.air().climb, 4.0f, 0.01f);
  EXPECT_GT(held.over(), 5.0f);
}

TEST(Wings, StayClosedWithoutAMountOrACeiling) {
  for (const float ceiling : {80.0f, 0.0f}) {
    const Terrain& terrain = Plain(ceiling);
    Flyer flyer(terrain, {});
    float highest = 0.0f;
    for (int tick = 0; tick < 40; ++tick) {
      flyer.Tick(0.0f, 0.0f, 1.0f, ceiling > 0.0f ? Pace() : kWinged);
      highest = std::max(highest, flyer.over());
    }
    EXPECT_FALSE(flyer.flying());
    EXPECT_LT(highest, 1.2f);
  }
}

TEST(Wings, StayClosedInWaterOverTheKnees) {
  const Terrain& meadows = Named("Meadows");
  int shallow = 0;
  int deep = 0;
  for (float x = -70.0f; x < -40.0f; x += 0.5f) {
    const Position at{.x = x, .z = 20.0f};
    const float depth = meadows.Depth(at);
    if (depth <= 0.0f || meadows.Swims(at)) {
      continue;
    }
    Flyer flyer(meadows, at);
    flyer.For(20, 0.0f, 0.0f, 1.0f);
    EXPECT_EQ(flyer.air().wings, depth <= meadows.shape().flight.wades) << x;
    ++(flyer.air().wings ? shallow : deep);
    Jumper jumper(meadows, at);
    jumper.Tick(0.0f, 0.0f, true);
    EXPECT_TRUE(jumper.flying()) << x;
  }
  EXPECT_GT(shallow, 0);
  EXPECT_GT(deep, 0);
}

TEST(Wings, KeepTheirHeightAndGlideToAStop) {
  Flyer flyer(Plain(80.0f), {});
  flyer.For(120, 0.0f, 0.0f, 1.0f);
  flyer.For(40, 1.0f, 0.0f, 0.0f);
  const float level = flyer.level();
  EXPECT_NEAR(flyer.air().drift_x, 9.0f, 0.01f);
  const Coordinate from = flyer.at().x;
  flyer.For(20, 1.0f, 0.0f, 0.0f);
  EXPECT_NEAR(flyer.at().x - from, 9.0f, 0.05f);
  EXPECT_NEAR(flyer.level(), level, 0.01f);
  flyer.For(40, 0.0f, 0.0f, 0.0f);
  EXPECT_FLOAT_EQ(flyer.air().drift_x, 0.0f);
  EXPECT_NEAR(flyer.level(), level, 0.01f);
  EXPECT_TRUE(flyer.flying());
}

TEST(Wings, LandSoftlyWithTheKeyDownAlone) {
  const Terrain& terrain = Plain(80.0f);
  Flyer flyer(terrain, {});
  flyer.For(60, 0.0f, 0.0f, 1.0f);
  int tick = 0;
  float fastest = 0.0f;
  float last = 0.0f;
  while (flyer.flying() && tick++ < 200) {
    const float before = flyer.level();
    flyer.Tick(0.0f, 0.0f, -1.0f);
    last = flyer.flying() ? (before - flyer.level()) / kTick : last;
    fastest = std::max(fastest, last);
  }
  EXPECT_LT(tick, 80);
  EXPECT_NEAR(fastest, 6.0f, 0.1f);
  EXPECT_LT(last, 2.5f);
  EXPECT_EQ(flyer.at().height, Coordinate());
  EXPECT_FALSE(flyer.air().wings);
}

TEST(Wings, ClimbUpToTheCeilingAndSlowDownBelowIt) {
  Flyer flyer(Plain(50.0f), {});
  float fading = 0.0f;
  for (int tick = 0; tick < 900; ++tick) {
    flyer.Tick(0.0f, 0.0f, 1.0f);
    if (flyer.level() > 43.0f && fading == 0.0f) {
      fading = flyer.air().climb;
    }
    ASSERT_LE(flyer.level(), 50.0f);
  }
  EXPECT_NEAR(fading, 2.0f, 0.3f);
  EXPECT_GT(flyer.level(), 47.0f);
}

TEST(Wings, LandOnAFloatingIslandAndStopUnderItsRock) {
  IslandShape shape = PlainShape(*ReadWorld(NANOMMO_CONTENT));
  shape.flight.ceiling = 90.0f;
  shape.sky_islands = {{.x = 90.0f,
                        .z = 20.0f,
                        .height = 40.0f,
                        .across = 40.0f,
                        .deep = 12.0f,
                        .open = 20.0f,
                        .seed = 4}};
  const Terrain land(1, shape);
  const float top =
      land.Level({.x = 90.0f, .z = 20.0f, .storey = SkyIslands::kStorey});
  Flyer rider(land, {.x = 30.0f, .z = 20.0f});
  for (int tick = 0; tick < 400 && rider.level() < top + 4.0f; ++tick) {
    rider.Tick(0.0f, 0.0f, 1.0f);
  }
  for (int tick = 0; tick < 400 && rider.at().x.metres() < 88.0f; ++tick) {
    rider.Tick(1.0f, 0.0f, 0.0f);
  }
  EXPECT_EQ(rider.at().storey, SkyIslands::kStorey);
  EXPECT_TRUE(rider.flying());
  rider.For(60, 0.0f, 0.0f, -1.0f);
  EXPECT_FALSE(rider.flying());
  EXPECT_EQ(rider.at().storey, SkyIslands::kStorey);
  EXPECT_EQ(rider.at().height, Coordinate());
  EXPECT_NEAR(rider.level(), top, 1.0f);
  rider.For(40, 0.0f, 0.0f, 1.0f);
  EXPECT_TRUE(rider.air().wings);
  EXPECT_GT(rider.level(), top + 3.0f);

  Flyer below(land, {.x = 90.0f, .z = 20.0f});
  below.For(600, 0.0f, 0.0f, 1.0f);
  EXPECT_TRUE(below.air().wings);
  EXPECT_EQ(below.at().storey, 0);
  EXPECT_GT(below.level(), 10.0f);
  EXPECT_LT(below.level(), top - 1.0f);
}

TEST(Wings, DropWhoeverLosesTheMount) {
  const Terrain& terrain = Plain(80.0f);
  Flyer flyer(terrain, {});
  flyer.For(200, 1.0f, 0.0f, 1.0f);
  ASSERT_GT(flyer.over(), 25.0f);
  float fastest = 0.0f;
  int tick = 0;
  while (flyer.flying() && tick++ < 200) {
    flyer.Tick(0.0f, 0.0f, 0.0f, Pace());
    fastest = std::max(fastest, -flyer.air().climb);
  }
  EXPECT_LT(tick, 60);
  EXPECT_FLOAT_EQ(fastest, terrain.shape().jump.fastest_fall);
}

TEST(Wings, StayOverTheTownAndClearOfSolids) {
  const Terrain& meadows = Named("Meadows");
  const FlightRules& rules = meadows.shape().flight;
  std::mt19937 random(11);
  std::uniform_real_distribution<float> turn(-0.5f, 0.5f);
  std::uniform_int_distribution<int> key(0, 9);
  constexpr float kBehind = 3.5f;
  int over_town = 0;
  int landings = 0;
  for (int flight = 0; flight < 60; ++flight) {
    float way = std::numbers::pi_v<float> * static_cast<float>(flight) / 30.0f;
    const float out = meadows.TownEdge(std::cos(way), std::sin(way)) + 26.0f;
    const std::optional<Position> start =
        meadows.Placed({.x = out * std::cos(way), .z = out * std::sin(way)});
    if (!start) {
      continue;
    }
    Flyer flyer(meadows, *start);
    flyer.For(20, 0.0f, 0.0f, 1.0f);
    way += std::numbers::pi_v<float>;
    float rise = 0.0f;
    for (int tick = 0; tick < 500; ++tick) {
      if (tick % 20 == 0) {
        way += turn(random);
        const int pressed = key(random);
        rise = pressed < 2 ? 1.0f : pressed < 5 ? -1.0f : 0.0f;
      }
      const bool flew = flyer.air().wings;
      flyer.Tick(std::cos(way), std::sin(way), rise);
      const Position at = flyer.at();
      const float x = at.x.metres();
      const float z = at.z.metres();
      const auto room = meadows.RoomAt(at.storey, at.x, at.z, flyer.level());
      ASSERT_TRUE(room || !Terrain::Aloft(at)) << x << " " << z;
      if (!flyer.air().wings) {
        landings += flew ? 1 : 0;
        ASSERT_FALSE(flew && meadows.InTown(x, z)) << x << " " << z;
        ASSERT_FALSE(flew && meadows.Swims(at)) << x << " " << z;
        if (meadows.InTown(x, z)) {
          break;
        }
        continue;
      }
      ASSERT_GE(flyer.level(), room->under);
      ASSERT_LE(flyer.level(), rules.ceiling);
      if (meadows.InTown(x, z)) {
        ++over_town;
        ASSERT_GE(flyer.level(), meadows.LowestFlight(x, z) - kBehind)
            << x << " " << z;
      }
    }
  }
  EXPECT_GT(over_town, 500);
  EXPECT_GT(landings, 10);
}

TEST(Wings, PassOverEachObstacle) {
  for (const std::string land : {"Meadows", "Ashlands"}) {
    const Terrain& terrain = Named(land);
    const float ceiling = terrain.shape().flight.ceiling;
    ASSERT_GT(ceiling, 0.0f) << land;
    for (const Footprint& footprint : terrain.footprints()) {
      EXPECT_TRUE(terrain.RoomAt(0, footprint.x, footprint.z, ceiling))
          << land << " " << footprint.x << " " << footprint.z;
    }
    const float edge = terrain.edge() - 1.0f;
    for (float x = -edge; x < edge; x += 1.5f) {
      for (float z = -edge; z < edge; z += 1.5f) {
        EXPECT_TRUE(!terrain.HasGround(x, z) ||
                    terrain.RoomAt(0, x, z, ceiling))
            << land << " " << x << " " << z;
      }
    }
  }
}

TEST(Wings, FlyOverASignpostOutsideTheTown) {
  Flyer flyer(Named("Meadows"), {.x = 71.4f, .z = 34.0f});
  constexpr Place kTo{-58.0f, -84.0f};
  for (int tick = 0; tick < 300; ++tick) {
    const float x = kTo.x - flyer.at().x.metres();
    const float z = kTo.z - flyer.at().z.metres();
    const float away = std::hypot(x, z);
    flyer.Tick(x / away, z / away, 1.0f);
  }
  EXPECT_LT(flyer.at().x.metres(), 0.0f);
  EXPECT_LT(flyer.at().z.metres(), 0.0f);
}

struct Case {
  std::string land;
  float reach;
};

class ClosedPlaces : public testing::TestWithParam<Case> {};

TEST_P(ClosedPlaces, StayClosedToJumps) {
  const Terrain& terrain = Named(GetParam().land);
  std::mt19937 random(7);
  std::vector<Position> starts;
  const float reach = GetParam().reach;
  std::vector<int> storeys = {0};
  if (terrain.storeys() != nullptr) {
    storeys = terrain.storeys()->storeys();
    storeys.push_back(0);
  }
  constexpr float kApart = 0.8f;
  for (const int storey : storeys) {
    for (float x = -reach; x <= reach; x += kApart) {
      for (float z = -reach; z <= reach; z += kApart) {
        const Position at{.x = x, .z = z, .storey = storey};
        const auto closed = [&](float dx, float dz) {
          return !terrain.Walkable(
              {.x = at.x + dx, .z = at.z + dz, .storey = storey});
        };
        if (terrain.Walkable(at) &&
            (closed(kApart, 0.0f) || closed(-kApart, 0.0f) ||
             closed(0.0f, kApart) || closed(0.0f, -kApart))) {
          starts.push_back(at);
        }
      }
    }
  }
  ASSERT_GT(starts.size(), 300u);
  std::ranges::shuffle(starts, random);
  starts.resize(std::min<std::size_t>(starts.size(), 1500));
  std::uniform_int_distribution<int> eighth(0, 7);
  std::uniform_int_distribution<int> hold(1, 9);
  int tops = 0;
  for (const Position& start : starts) {
    Jumper jumper(terrain, start);
    const bool inside = terrain.InTown(start.x.metres(), start.z.metres());
    bool gate = false;
    for (int jump = 0; jump < 6; ++jump) {
      const float turn =
          std::numbers::pi_v<float> * static_cast<float>(eighth(random)) / 4.0f;
      const int held = hold(random);
      int tick = 0;
      do {
        jumper.Tick(std::cos(turn), std::sin(turn), tick < held);
        const Position at = jumper.at();
        ASSERT_FALSE(InsideClosed(terrain, at))
            << at.x << " " << at.z << " from " << start.x << " " << start.z;
        ASSERT_LE(std::abs(at.x.metres()), terrain.edge());
        ASSERT_LE(std::abs(at.z.metres()), terrain.edge());
        const float half = terrain.shape().town.way_in / 2.0f + 0.5f;
        gate = gate || std::abs(at.x.metres()) < half ||
               std::abs(at.z.metres()) < half;
        ASSERT_TRUE(gate ||
                    terrain.InTown(at.x.metres(), at.z.metres()) == inside)
            << at.x << " " << at.z << " from " << start.x << " " << start.z;
      } while ((++tick < 9 || jumper.flying()) && tick < 200);
      ASSERT_LT(tick, 200) << jumper.at().x << " " << jumper.at().z << " "
                           << jumper.at().height;
      const Position at = jumper.at();
      if (Terrain::Aloft(at)) {
        ++tops;
        ASSERT_TRUE(terrain.RoomAt(at.storey, at.x, at.z, terrain.Level(at)));
      } else {
        ASSERT_TRUE(terrain.Walkable(at) || terrain.Swims(at) ||
                    terrain.Depth(at) > 0.0f)
            << at.x << " " << at.z << " on " << at.storey << " from " << start.x
            << " " << start.z << " on " << start.storey;
        Position step = at;
        Air air;
        bool free = false;
        for (int side = 0; side < 8 && !free; ++side) {
          step = at;
          const float way =
              std::numbers::pi_v<float> * static_cast<float>(side) / 4.0f;
          Move(terrain, step, air, {.x = std::cos(way), .z = std::sin(way)},
               kTick);
          free = !(step == at);
        }
        ASSERT_TRUE(free) << "stuck at " << at.x << " " << at.z;
      }
    }
  }
  EXPECT_GT(tops, 5);
}

INSTANTIATE_TEST_SUITE_P(Lands, ClosedPlaces,
                         testing::Values(Case{"Meadows", 45.0f},
                                         Case{"Candlemere", 80.0f}),
                         [](const auto& named) {
                           std::string name = named.param.land;
                           std::erase_if(name, [](char letter) {
                             return letter == ' ' || letter == '\'';
                           });
                           return name;
                         });

}  // namespace
}  // namespace nanommo
