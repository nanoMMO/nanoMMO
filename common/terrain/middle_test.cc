#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

// Meters. A tile away on both axes, to tell one mixed up from the other.
constexpr Place kMiddle{.x = -512.0f, .z = 512.0f};

// Meters. A float is this exact at the far end of the tile, after the few sums
// that a height is made of.
constexpr float kClose = 5e-4f;

Position Moved(Position at) {
  at.x += kMiddle.x;
  at.z += kMiddle.z;
  return at;
}

float LengthOf(Position from, const std::vector<Position>& way) {
  float length = 0.0f;
  for (const Position& next : way) {
    length += DistanceBetween(from, next);
    from = next;
  }
  return length;
}

/// A land of the game around (0, 0) and the same one around kMiddle.
class MiddleTest : public ::testing::TestWithParam<int> {
 protected:
  static Terrain LandAround(Place middle) {
    static const world::World world = *ReadWorld(NANOMMO_CONTENT);
    return Terrain(1 + Lands()[GetParam()].seed, ShapeOf(world, GetParam()),
                   middle);
  }

  /// Calls `check` with places all over the land. They are at multiples of
  /// 1/1024 m, which a float holds exactly in both tiles, and beside the
  /// quarters of a meter that walls lie on.
  template <typename Check>
  static void AllOver(float apart, const Check& check) {
    for (float x = -257.375f + 3.0f / 1024.0f; x < 258.0f; x += apart) {
      for (float z = -257.625f + 5.0f / 1024.0f; z < 258.0f; z += apart) {
        check(x, z);
      }
    }
  }

  const Terrain home_ = LandAround({});
  const Terrain moved_ = LandAround(kMiddle);
};

TEST_P(MiddleTest, HasTheSameGround) {
  for (int j = 0; j <= home_.cells(); ++j) {
    for (int i = 0; i <= home_.cells(); ++i) {
      ASSERT_EQ(moved_.Corner(i, j), home_.Corner(i, j));
    }
  }
  EXPECT_EQ(moved_.CornerAt(3, 5).x, home_.CornerAt(3, 5).x + kMiddle.x);
  EXPECT_EQ(moved_.CornerAt(3, 5).z, home_.CornerAt(3, 5).z + kMiddle.z);
  AllOver(1.375f, [this](float x, float z) {
    const Place at = moved_.InWorld({.x = x, .z = z});
    ASSERT_EQ(moved_.Height(at.x, at.z), home_.Height(x, z));
    ASSERT_EQ(moved_.TownEdge(at.x, at.z), home_.TownEdge(x, z));
    ASSERT_EQ(moved_.InTown(at.x, at.z), home_.InTown(x, z));
    ASSERT_EQ(moved_.InTheWall(at.x, at.z), home_.InTheWall(x, z));
    ASSERT_EQ(moved_.LowestFlight(at.x, at.z), home_.LowestFlight(x, z));
    ASSERT_EQ(moved_.FromCrag(at.x, at.z), home_.FromCrag(x, z));
    ASSERT_EQ(moved_.FromCanyons(at.x, at.z), home_.FromCanyons(x, z));
  });
}

TEST_P(MiddleTest, HasTheSameTreesRocksAndBuildings) {
  const auto same = [](const auto& moved, const auto& home) {
    ASSERT_EQ(moved.size(), home.size());
    for (std::size_t k = 0; k < home.size(); ++k) {
      ASSERT_NEAR(moved[k].x, home[k].x + kMiddle.x, kClose);
      ASSERT_NEAR(moved[k].z, home[k].z + kMiddle.z, kClose);
      ASSERT_EQ(moved[k].yaw, home[k].yaw);
    }
  };
  same(moved_.trees(), home_.trees());
  for (std::size_t k = 0; k < home_.trees().size(); ++k) {
    ASSERT_EQ(moved_.trees()[k].seed, home_.trees()[k].seed);
  }
  same(moved_.rocks(), home_.rocks());
  same(moved_.footprints(), home_.footprints());
  same(moved_.rooms(), home_.rooms());
  for (int r = 0; r < std::ssize(home_.rocks()); ++r) {
    ASSERT_EQ(moved_.RockTopAt(r).height, home_.RockTopAt(r).height);
    ASSERT_NEAR(moved_.RockFoot(moved_.rocks()[r]),
                home_.RockFoot(home_.rocks()[r]), kClose);
  }
  ASSERT_EQ(moved_.bridges().size(), home_.bridges().size());
  for (std::size_t k = 0; k < home_.bridges().size(); ++k) {
    EXPECT_FLOAT_EQ(moved_.bridges()[k].to_z,
                    home_.bridges()[k].to_z + kMiddle.z);
    EXPECT_EQ(moved_.bridges()[k].from_height, home_.bridges()[k].from_height);
  }
  if (home_.town() > 0.0f) {
    for (int way = 0; way < 4; ++way) {
      const Place at = home_.WayIn(way);
      EXPECT_NEAR(moved_.WayIn(way).x, at.x + kMiddle.x, kClose);
      EXPECT_NEAR(moved_.WayIn(way).z, at.z + kMiddle.z, kClose);
    }
  }
}

TEST_P(MiddleTest, HasItsShapeInTheWorld) {
  const IslandShape& home = home_.shape();
  const IslandShape& moved = moved_.shape();
  ASSERT_EQ(moved.channels.size(), home.channels.size());
  for (std::size_t k = 0; k < home.channels.size(); ++k) {
    for (std::size_t i = 0; i < home.channels[k].route.size(); ++i) {
      EXPECT_FLOAT_EQ(moved.channels[k].route[i].z,
                      home.channels[k].route[i].z + kMiddle.z);
    }
  }
  EXPECT_FLOAT_EQ(moved.crossing.z, home.crossing.z + kMiddle.z);
  EXPECT_FLOAT_EQ(moved.crag.z, home.crag.z + kMiddle.z);
  EXPECT_FLOAT_EQ(moved.cone_z, home.cone_z + kMiddle.z);
  for (std::size_t k = 0; k < home.terminals.size(); ++k) {
    const Terminal& terminal = moved.terminals[k];
    EXPECT_TRUE(moved_.AtATerminal(terminal.x, terminal.z));
    EXPECT_FALSE(moved_.AtATerminal(home.terminals[k].x, home.terminals[k].z));
  }
}

TEST_P(MiddleTest, IsWalkedAndSwumInTheSamePlaces) {
  // Of 140,000. On the edge of a trunk the last bit of a float decides.
  constexpr int kMostOnAnEdge = 3;
  int walkable = 0;
  int others = 0;
  AllOver(1.375f, [&](float x, float z) {
    const Place at = moved_.InWorld({.x = x, .z = z});
    others += moved_.Walkable(at.x, at.z) != home_.Walkable(x, z) ? 1 : 0;
    others += moved_.Swimmable(at.x, at.z) != home_.Swimmable(x, z) ? 1 : 0;
    ASSERT_EQ(moved_.OnTheCliff(at.x, at.z), home_.OnTheCliff(x, z));
    ASSERT_EQ(moved_.InABuilding(at.x, at.z), home_.InABuilding(x, z));
    ASSERT_EQ(moved_.AtCrossing(at.x, at.z), home_.AtCrossing(x, z));
    const Position here{.x = x, .z = z};
    ASSERT_NEAR(moved_.Depth(Moved(here)), home_.Depth(here), kClose);
    ASSERT_NEAR(moved_.Inset(Moved(here)), home_.Inset(here), kClose);
    others += moved_.Step(Moved(here), at.x + 0.25f, at.z) !=
                      home_.Step(here, x + 0.25f, z)
                  ? 1
                  : 0;
    walkable += home_.Walkable(x, z) ? 1 : 0;
  });
  EXPECT_GT(walkable, 1000);
  EXPECT_LE(others, kMostOnAnEdge);
}

TEST_P(MiddleTest, HasTheSameFloorsAndTops) {
  int floors = 0;
  AllOver(2.125f, [&](float x, float z) {
    const Place at = moved_.InWorld({.x = x, .z = z});
    for (const float height : {-6.0f, 3.0f, 9.0f, 16.0f, 30.0f, 150.0f}) {
      ASSERT_NEAR(moved_.HeightUnder(at.x, height, at.z),
                  home_.HeightUnder(x, height, z), kClose)
          << x << ", " << z;
      ASSERT_NEAR(moved_.Top(at.x, at.z, height), home_.Top(x, z, height),
                  kClose)
          << x << ", " << z;
      const int storey = home_.Under(x, height, z).storey;
      ASSERT_EQ(moved_.Under(at.x, height, at.z).storey, storey);
      const std::optional<Room> home = home_.RoomAt(storey, x, z, height);
      const std::optional<Room> moved =
          moved_.RoomAt(storey, at.x, at.z, height);
      ASSERT_EQ(moved.has_value(), home.has_value()) << x << ", " << z;
      if (home) {
        ASSERT_NEAR(moved->under, home->under, kClose) << x << ", " << z;
        ASSERT_EQ(moved->carries, home->carries);
      }
      floors += storey != 0 ? 1 : 0;
    }
  });
  EXPECT_EQ(floors > 0,
            home_.storeys() != nullptr && !Lands()[GetParam()].dungeon);
}

TEST_P(MiddleTest, HasTheSameSkyIslands) {
  ASSERT_EQ(moved_.sky() == nullptr, home_.sky() == nullptr);
  if (home_.sky() == nullptr) {
    return;
  }
  const SkyIslands& home = *home_.sky();
  const SkyIslands& moved = *moved_.sky();
  EXPECT_EQ(moved.lowest(), home.lowest());
  EXPECT_EQ(moved.highest(), home.highest());
  EXPECT_EQ(moved.ground().trees().size(), home.ground().trees().size());
  ASSERT_EQ(moved.streams().size(), home.streams().size());
  for (std::size_t k = 0; k < home.streams().size(); ++k) {
    EXPECT_FLOAT_EQ(moved.streams()[k].lip.z,
                    home.streams()[k].lip.z + kMiddle.z);
  }
  for (int island = 0; island < std::ssize(home.islands()); ++island) {
    ASSERT_EQ(moved.spurs(island).size(), home.spurs(island).size());
    EXPECT_FLOAT_EQ(moved.spurs(island).front().at.z,
                    home.spurs(island).front().at.z + kMiddle.z);
  }
  AllOver(1.375f, [&](float x, float z) {
    ASSERT_EQ(moved.At(x + kMiddle.x, z + kMiddle.z), home.At(x, z));
    const std::optional<float> top = home.Top(x, z);
    if (top) {
      ASSERT_NEAR(*moved.Top(x + kMiddle.x, z + kMiddle.z), *top, kClose);
      ASSERT_NEAR(*moved.Underside(x + kMiddle.x, z + kMiddle.z),
                  *home.Underside(x, z), 0.01f);
    }
  });
}

TEST_P(MiddleTest, HasTheSamePaths) {
  Paths home(home_);
  Paths moved(moved_);
  // The walls of a castle and of some houses stand on whole half meters, as the
  // points of a square do, and there the last bit of a float decides.
  constexpr int kMostOnAWall = 64;
  int other_squares = 0;
  AllOver(1.0f, [&](float x, float z) {
    const Place at{.x = x, .z = z};
    const Place there = moved_.InWorld({.x = x, .z = z});
    if (moved.Open(there) != home.Open(at) ||
        moved.Wet(there) != home.Wet(at)) {
      ++other_squares;
    }
  });
  EXPECT_LE(other_squares, kMostOnAWall);
  int routes = 0;
  const Position from =
      home_.Standing({.x = 0.5f, .z = 12.5f}).value_or(Position{});
  AllOver(46.0f, [&](float x, float z) {
    const Position to{.x = x, .z = z};
    if (!home_.Walkable(to)) {
      return;
    }
    const std::vector<Position> route = home.Route(home_, from, to);
    const std::vector<Position> other =
        moved.Route(moved_, Moved(from), Moved(to));
    ASSERT_EQ(other.empty(), route.empty()) << x << ", " << z;
    if (route.empty()) {
      return;
    }
    // A line over the corner of a square can keep one more turn on it.
    constexpr float kTurn = 0.05f;
    ASSERT_NEAR(LengthOf(Moved(from), other), LengthOf(from, route), kTurn)
        << x << ", " << z;
    ASSERT_NEAR(other.back().x.metres(), Moved(route.back()).x.metres(),
                0.002f);
    ASSERT_NEAR(other.back().z.metres(), Moved(route.back()).z.metres(),
                0.002f);
    ++routes;
  });
  EXPECT_GT(routes, 3);
}

INSTANTIATE_TEST_SUITE_P(Lands, MiddleTest, ::testing::Range(0, 5));

}  // namespace
}  // namespace nanommo
