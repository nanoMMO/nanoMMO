#include "client/scenery/canyons.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/render/camera.h"
#include "client/render/triangles.h"
#include "client/scenery/buildings.h"
#include "client/scenery/lobby.h"
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

class CanyonsTest : public testing::Test {
 protected:
  const nanommo::world::World world_ = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int battle_ = nanommo::BattleLandOf(world_);
  const nanommo::world::Land land_ = nanommo::LandOf(world_, battle_);
  const nanommo::Terrain terrain_{1 + land_.seed(),
                                  nanommo::ShapeOf(world_, battle_)};
};

}  // namespace

TEST_F(CanyonsTest, StandsItsColumnsOnTheRockOnly) {
  const std::vector<nanommo::CanyonPiece> columns =
      nanommo::CanyonColumns(terrain_, land_.canyons());
  EXPECT_GT(columns.size(), 1000u);
  int tall = 0;
  std::size_t triangles = 0;
  for (const nanommo::CanyonPiece& column : columns) {
    const float out = terrain_.FromCanyons(column.at.x, column.at.z);
    EXPECT_GT(out, -0.5f);
    float top = 0.0f;
    for (const nanommo::Face& face : column.faces) {
      EXPECT_EQ(face.color.a, nanommo::kGlass);
      top = std::max({top, face.a.y, face.b.y, face.c.y});
    }
    triangles += column.faces.size();
    if (out > 3.0f) {
      EXPECT_GT(top, land_.canyons().top() - 4.0f);
      ++tall;
    }
  }
  EXPECT_GT(tall, 500);
  EXPECT_LT(triangles, 120000u);
}

TEST_F(CanyonsTest, KeepsItsColumnsUnderTheFloorOfTheLobby) {
  const nanommo::Lobby lobby(nanommo::ReadContent(NANOMMO_CONTENT)->campus,
                             terrain_);
  int under = 0;
  for (const nanommo::CanyonPiece& column :
       nanommo::CanyonColumns(terrain_, land_.canyons())) {
    if (!lobby.Inside(column.at.x, column.at.z)) {
      continue;
    }
    ++under;
    for (const nanommo::Face& face : column.faces) {
      ASSERT_LT(std::max({face.a.y, face.b.y, face.c.y}), lobby.floor());
    }
  }
  EXPECT_GT(under, 100);
}

TEST_F(CanyonsTest, OpensEachBaseToThreeWays) {
  int bases = 0;
  for (const auto& court : land_.canyons().courts()) {
    if (court.emblem() == nanommo::factions::EMBLEM_NONE) {
      continue;
    }
    ++bases;
    const std::vector<nanommo::Gateway> gateways =
        nanommo::GatewaysOf(terrain_, court);
    ASSERT_EQ(gateways.size(), 3u);
    for (const nanommo::Gateway& gateway : gateways) {
      const float wide = 2.0f * court.radius() * std::sin(gateway.half);
      EXPECT_GT(wide, 8.0f);
      EXPECT_LT(wide, 24.0f);
      const float x = court.x() + court.radius() * std::sin(gateway.middle);
      const float z = court.z() - court.radius() * std::cos(gateway.middle);
      EXPECT_TRUE(terrain_.Walkable(x, z));
    }
  }
  EXPECT_EQ(bases, 3);
}

TEST_F(CanyonsTest, BuildsNothingInTheWaysBelowTheArches) {
  for (const nanommo::CanyonPiece& piece :
       nanommo::Strongholds(terrain_, land_.canyons())) {
    for (const nanommo::Face& face : piece.faces) {
      const Vector3 middle{(face.a.x + face.b.x + face.c.x) / 3.0f,
                           (face.a.y + face.b.y + face.c.y) / 3.0f,
                           (face.a.z + face.b.z + face.c.z) / 3.0f};
      const float over = middle.y - land_.canyons().floor();
      if (over < 0.3f || over > 4.0f) {
        continue;
      }
      EXPECT_GT(terrain_.FromCanyons(middle.x, middle.z), -0.8f)
          << middle.x << ", " << middle.z;
    }
  }
}

TEST_F(CanyonsTest, KeepsTheCameraBackFromAPlayerAtTheRock) {
  std::vector<Vector2> middles;
  for (const auto& way : land_.canyons().ways()) {
    middles.push_back({0.5f * (way.through(0).x() + way.through(1).x()),
                       0.5f * (way.through(0).z() + way.through(1).z())});
  }
  for (const auto& court : land_.canyons().courts()) {
    middles.push_back({court.x(), court.z()});
  }
  const float floor = land_.canyons().floor();
  int close = 0;
  int through = 0;
  int all = 0;
  for (const Vector2& middle : middles) {
    for (int turn = 0; turn < 12; ++turn) {
      const float yaw = std::numbers::pi_v<float> * turn / 6.0f;
      const Vector2 way{std::sin(yaw), std::cos(yaw)};
      float out = 0.0f;
      while (terrain_.FromCanyons(middle.x + out * way.x,
                                  middle.y + out * way.y) < -0.4f) {
        out += 0.2f;
      }
      const float x = middle.x + out * way.x;
      const float z = middle.y + out * way.y;
      nanommo::FollowCamera camera;
      camera.Face(yaw + std::numbers::pi_v<float>);
      for (int frame = 0; frame < 120; ++frame) {
        camera.Update({x, terrain_.Height(x, z), z}, 0.0f, 0.0f, 0.0f, terrain_,
                      {}, 1.0f / 60.0f);
      }
      const Vector3 eye = camera.camera().position;
      const float far = Vector3Distance(eye, camera.camera().target);
      close += far < 4.5f || eye.y > floor + 8.0f;
      ++all;
      through += far > 6.5f && terrain_.FromCanyons(eye.x, eye.z) > 0.0f;
    }
  }
  EXPECT_GT(all, 150);
  EXPECT_GT(through, all / 2);
  EXPECT_LE(close, all / 10);
}

TEST_F(CanyonsTest, KeepsTheCameraOutOfTheRock) {
  for (const auto& way : land_.canyons().ways()) {
    const auto& a = way.through(0);
    const auto& b = way.through(1);
    nanommo::FollowCamera camera;
    for (int frame = 0; frame < 400; ++frame) {
      const float share = static_cast<float>(frame) / 400.0f;
      const float x = std::lerp(a.x(), b.x(), share);
      const float z = std::lerp(a.z(), b.z(), share);
      camera.Update({x, terrain_.Height(x, z), z}, 0.02f, 0.0f, 0.0f, terrain_,
                    {}, 1.0f / 60.0f);
      const Vector3 from = camera.camera().target;
      const Vector3 to = camera.camera().position;
      const float far = Vector3Distance(from, to);
      EXPECT_GE(
          nanommo::ClearFor(from, Vector3Normalize(Vector3Subtract(to, from)),
                            far, terrain_),
          far - 0.6f)
          << from.x << ", " << from.z;
    }
  }
}

TEST_F(CanyonsTest, HangsTheColorsOfEachFactionInItsBase) {
  const std::vector<nanommo::Mover> flags =
      nanommo::StrongholdFlags(terrain_, land_.canyons());
  EXPECT_GE(flags.size(), 12u);
  for (const nanommo::Mover& flag : flags) {
    EXPECT_EQ(flag.kind, nanommo::Mover::Kind::kHung);
    EXPECT_NE(flag.emblem, nanommo::factions::EMBLEM_NONE);
    EXPECT_GT(flag.at.y - flag.drop, land_.canyons().floor() + 2.0f);
  }
}
