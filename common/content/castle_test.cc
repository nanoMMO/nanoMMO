#include "common/content/castle.h"

#include <algorithm>
#include <deque>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

const world::World& TheWorld() {
  static const auto* const world =
      new world::World(*ReadWorld(NANOMMO_CONTENT));
  return *world;
}

int CastleLand() {
  TheWorld();
  return LandNamed("Candlemere");
}

castle::Castle Castle() { return LandOf(TheWorld(), CastleLand()).castle(); }

const Terrain& Land() {
  static const auto* const land = [] {
    const int castle = CastleLand();
    return new Terrain(1 + Lands()[castle].seed, ShapeOf(TheWorld(), castle));
  }();
  return *land;
}

template <typename Change>
std::string Refusal(Change change) {
  castle::Castle castle = Castle();
  change(castle);
  return std::string(CheckCastle(castle, "Candlemere").message());
}

TEST(Castle, IsTheSizeOfOne) {
  const castle::Castle castle = Castle();
  EXPECT_EQ(CheckCastle(castle, "Candlemere").message(), "");
  const Storeys::Bounds& bounds = Land().castle()->bounds();
  EXPECT_GT(bounds.x1 - bounds.x0, 120.0f);
  int cones = 0;
  std::set<float> tops;
  float tallest = 0.0f;
  for (const castle::Tower& tower : castle.towers()) {
    if (tower.top() == castle::Tower::CONE) {
      ++cones;
      const float top = FloorOf(castle, tower.lowest() + tower.floors()) +
                        tower.roof() - castle.crag().height();
      tops.insert(top);
      tallest = std::max(tallest, top);
    }
  }
  EXPECT_GE(cones, 6);
  EXPECT_GE(tops.size(), 5u);
  EXPECT_GT(tallest, 60.0f);
}

TEST(Castle, HasAWayOnFootToEachOfItsRooms) {
  constexpr float kApart = 0.5f;
  const Terrain& land = Land();
  const Storeys& storeys = *land.storeys();
  const auto at = [](int i, int j, int storey) {
    return Position{kApart * static_cast<float>(i),
                    kApart * static_cast<float>(j), storey};
  };
  using Spot = std::tuple<int, int, int>;
  const auto start = land.castle()->plan().ways_in.at(0);
  const Spot first{static_cast<int>(start[0] / kApart),
                   static_cast<int>(start[1] / kApart), 0};
  std::set<Spot> seen{first};
  std::deque<Spot> open{first};
  while (!open.empty()) {
    const auto [i, j, storey] = open.front();
    open.pop_front();
    const Position from = at(i, j, storey);
    for (const auto& [di, dj] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
      Position half = from;
      half.x += kApart / 2.0f * static_cast<float>(di);
      half.z += kApart / 2.0f * static_cast<float>(dj);
      if (!storeys.Has(half.x.metres(), half.z.metres()) &&
          from.z.metres() > start[1] + 1.0f) {
        continue;
      }
      const std::optional<int> on_half = land.Step(from, half.x, half.z);
      if (!on_half) {
        continue;
      }
      half.storey = *on_half;
      const Position to = at(i + di, j + dj, 0);
      const std::optional<int> on = land.Step(half, to.x, to.z);
      if (on && seen.insert({i + di, j + dj, *on}).second) {
        open.push_back({i + di, j + dj, *on});
      }
    }
  }
  const auto feet = [&](int storey) {
    const Storeys::Bounds bounds = land.castle()->BoundsOf(storey);
    std::pair<int, int> spots;
    for (int i = static_cast<int>(bounds.x0 / kApart);
         i <= static_cast<int>(bounds.x1 / kApart); ++i) {
      for (int j = static_cast<int>(bounds.z0 / kApart);
           j <= static_cast<int>(bounds.z1 / kApart); ++j) {
        if (land.Walkable(at(i, j, storey))) {
          ++spots.first;
          spots.second += seen.contains({i, j, storey}) ? 1 : 0;
        }
      }
    }
    return spots;
  };
  EXPECT_GE(storeys.storeys().size(), 9u);
  for (const int storey : storeys.storeys()) {
    const auto [walkable, reached] = feet(storey);
    EXPECT_GT(walkable, 100) << "storey " << storey;
    EXPECT_GE(reached, walkable * 98 / 100) << "storey " << storey;
  }
}

TEST(Castle, NoFloorIsUnderAnotherByLessThanAWalker) {
  const Terrain& land = Land();
  const Storeys& storeys = *land.storeys();
  for (float x = land.castle()->bounds().x0; x < land.castle()->bounds().x1;
       x += 0.7f) {
    for (float z = land.castle()->bounds().z0; z < land.castle()->bounds().z1;
         z += 0.7f) {
      std::optional<float> under;
      for (const int storey : storeys.storeys()) {
        const Position at{x, z, storey};
        const std::optional<float> floor = storeys.Height(storey, x, z);
        if (storey == 1 && land.Walkable({x, z, 0})) {
          under = land.Height(x, z);
        }
        if (floor && under) {
          EXPECT_GT(*floor - *under, Storeys::kHead)
              << x << ", " << z << " on storey " << storey;
        }
        if (floor && land.Walkable(at)) {
          under = *floor;
        }
      }
    }
  }
}

TEST(Castle, RefusesPartsThatDontAddUp) {
  EXPECT_EQ(Refusal([](auto& castle) { castle.set_storey(2.0f); }),
            "Candlemere's castle has storeys of 2 m, which leaves no room to "
            "walk under a floor");
  EXPECT_EQ(
      Refusal([](auto& castle) { castle.mutable_towers(3)->set_stair(5.5f); }),
      "Candlemere's castle has a stair in star tower that's too narrow "
      "to walk on");
  EXPECT_EQ(Refusal([](auto& castle) { castle.mutable_towers(3)->set_to(9); }),
            "Candlemere's castle has a stair in star tower that starts or "
            "ends on a storey it doesn't have");
  EXPECT_EQ(
      Refusal([](auto& castle) { castle.mutable_doors(0)->set_z(20.0f); }),
      "Candlemere's castle has a door at 0, 20 on storey 0, which has "
      "no wall there to go through");
}

}  // namespace
}  // namespace nanommo
