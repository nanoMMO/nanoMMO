#include "client/scenery/stone_wall.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>

#include "client/scenery/creepers.h"
#include "client/scenery/wall_line.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Terrain;
using nanommo::WallPiece;

struct Walled {
  Walled()
      : world(*nanommo::ReadWorld(NANOMMO_CONTENT)),
        own(nanommo::LandOf(world, 0)),
        terrain(1 + own.seed(), nanommo::ShapeOf(world, 0)) {}

  nanommo::world::StoneWall& wall() {
    return *own.mutable_town()->mutable_stone_wall();
  }
  std::vector<WallPiece> Build() const {
    return nanommo::StoneWall(terrain, own.town());
  }
  float Past(const Vector3& at) const {
    return std::hypot(at.x, at.z) - terrain.TownEdge(at.x, at.z);
  }
  float Up(const Vector3& at) const {
    return at.y - terrain.Height(at.x, at.z);
  }

  nanommo::world::World world;
  nanommo::world::Land own;
  Terrain terrain;
};

template <typename Visit>
void EachStone(const std::vector<WallPiece>& pieces, const Visit& visit) {
  for (const WallPiece& piece : pieces) {
    for (const nanommo::Face& face : piece.stones) {
      visit(face.a);
      visit(face.b);
      visit(face.c);
    }
  }
}

template <typename Visit>
void EachLeaf(const std::vector<WallPiece>& pieces, const Visit& visit) {
  for (const WallPiece& piece : pieces) {
    for (const nanommo::Leaf& leaf : piece.leaves) {
      visit(leaf);
    }
  }
}

}  // namespace

TEST(StoneWall, IsBuiltTheSameEachTime) {
  const Walled town;
  const std::vector<WallPiece> once = town.Build();
  const std::vector<WallPiece> again = town.Build();
  ASSERT_EQ(once.size(), again.size());
  for (std::size_t k = 0; k < once.size(); ++k) {
    ASSERT_EQ(once[k].stones.size(), again[k].stones.size());
    ASSERT_EQ(once[k].leaves.size(), again[k].leaves.size());
    EXPECT_EQ(once[k].stones.back().a.x, again[k].stones.back().a.x);
  }
}

TEST(StoneWall, StandsWhereItBlocksThePlayers) {
  const Walled town;
  const float half = town.terrain.shape().town.wall_out;
  const float lane = town.terrain.shape().town.way_in / 2.0f;
  float highest = 0.0f;
  EachStone(town.Build(), [&](const Vector3& at) {
    const float up = town.Up(at);
    highest = std::max(highest, up);
    if (up > 0.0f && up < 1.8f) {
      EXPECT_LT(std::abs(town.Past(at)), half + 0.5f);
      EXPECT_GT(std::max(std::abs(at.x), std::abs(at.z)), lane);
      EXPECT_GT(std::min(std::abs(at.x), std::abs(at.z)), lane - 0.35f);
    }
  });
  EXPECT_GT(highest, town.terrain.wall_height());
}

TEST(StoneWall, HasEqualBlocksWithoutUnevennessAndWear) {
  Walled town;
  nanommo::world::StoneWall& wall = town.wall();
  wall.set_uneven(0.0f);
  wall.set_worn(0.0f);
  const nanommo::WallShape shape(wall);
  for (float along = 0.0f; along < 60.0f; along += 1.3f) {
    EXPECT_EQ(shape.Lost(along), 0);
    EXPECT_NEAR(shape.Top(along), wall.height(), 1e-3f);
    EXPECT_NEAR(shape.Edge(4, along) - shape.Edge(3, along),
                shape.Edge(8, along) - shape.Edge(7, along), 1e-3f);
  }
}

TEST(Creepers, ClimbFromTheFootAndKeepOutOfTheGates) {
  const Walled town;
  const float lane = town.terrain.shape().town.way_in / 2.0f;
  int low = 0;
  int middle = 0;
  int high = 0;
  EachLeaf(town.Build(), [&](const nanommo::Leaf& leaf) {
    const Vector3& at = leaf.face.a;
    EXPECT_GT(std::min(std::abs(at.x), std::abs(at.z)), lane);
    const float up = town.Up(at);
    low += up < 1.3f;
    middle += up >= 1.3f && up < 2.6f;
    high += up >= 2.6f && up < 3.9f;
    for (const float sway : leaf.sway) {
      EXPECT_LE(sway, 0.08f);
    }
  });
  EXPECT_GT(low, middle);
  EXPECT_GT(middle, high);
  EXPECT_GT(high, 0);
}

TEST(Creepers, LeaveTheRestOfTheWallBare) {
  Walled town;
  town.wall().set_tufts(0.0f);
  const auto covered = [&] {
    constexpr int kStretches = 140;
    std::array<int, kStretches> leaves{};
    EachLeaf(town.Build(), [&](const nanommo::Leaf& leaf) {
      const Vector3& at = leaf.face.a;
      if (town.Past(at) > 0.0f && town.Up(at) < 1.0f) {
        const float turn = 0.5f + std::atan2(at.z, at.x) / (2.0f * PI);
        ++leaves.at(static_cast<int>(turn * kStretches) % kStretches);
      }
    });
    return static_cast<float>(std::ranges::count_if(
               leaves, [](int count) { return count > 20; })) /
           kStretches;
  };
  const float usual = covered();
  EXPECT_GT(usual, 0.3f);
  EXPECT_LT(usual, 0.8f);
  town.wall().mutable_creeper()->set_share(0.15f);
  EXPECT_LT(covered(), 0.7f * usual);
  town.wall().clear_creeper();
  EXPECT_EQ(covered(), 0.0f);
}
