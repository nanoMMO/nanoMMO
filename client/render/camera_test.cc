#include "client/render/camera.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/scenery/buildings.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace {

float Behind(const nanommo::FollowCamera& camera) {
  return Vector3Distance(camera.camera().position, camera.camera().target);
}

void Settle(nanommo::FollowCamera& camera,
            const std::vector<nanommo::Bulk>& bulks, float seconds) {
  const nanommo::Terrain terrain;
  constexpr float kStep = 1.0f / 60.0f;
  for (float at = 0.0f; at < seconds; at += kStep) {
    camera.Update({}, 0.0f, 0.0f, 0.0f, terrain, bulks, kStep);
  }
}

const nanommo::Bulk kHouse = {
    .at = {0.0f, 0.0f, 8.0f}, .half_x = 3.0f, .half_z = 2.0f, .high = 9.0f};

}  // namespace

TEST(FollowCamera, ComesInFrontOfAHouseAndBacksOutAgain) {
  nanommo::FollowCamera camera;
  Settle(camera, {}, 2.0f);
  const float open = Behind(camera);
  EXPECT_GT(open, 10.0f);
  Settle(camera, {kHouse}, 2.0f);
  EXPECT_LT(camera.camera().position.z, 6.0f);
  EXPECT_GT(Behind(camera), nanommo::FollowCamera::kCornered);
  Settle(camera, {}, 0.1f);
  EXPECT_LT(Behind(camera), open - 1.0f) << "it backs out at leisure";
  Settle(camera, {}, 4.0f);
  EXPECT_NEAR(Behind(camera), open, 0.1f);
}

TEST(Hides, WhatHangsBeforeThePlayerAlone) {
  const Vector3 eye = {0.0f, 4.0f, 10.0f};
  const Vector3 player = {0.0f, 1.0f, 0.0f};
  const BoundingBox sign = {{-0.5f, 2.5f, 6.9f}, {0.5f, 3.5f, 7.1f}};
  EXPECT_TRUE(nanommo::Hides(sign, eye, player));
  const auto moved = [&](Vector3 by) {
    return BoundingBox{Vector3Add(sign.min, by), Vector3Add(sign.max, by)};
  };
  EXPECT_FALSE(nanommo::Hides(moved({2.0f, 0.0f, 0.0f}), eye, player));
  EXPECT_FALSE(nanommo::Hides(moved({0.0f, 0.0f, -9.0f}), eye, player));
  EXPECT_FALSE(nanommo::Hides(moved({0.0f, 0.0f, 5.0f}), eye, player));
}

TEST(FollowCamera, LooksFromHigherInACorner) {
  nanommo::FollowCamera camera;
  Settle(camera, {}, 2.0f);
  const float before =
      (camera.camera().position.y - camera.camera().target.y) / Behind(camera);
  nanommo::Bulk close = kHouse;
  close.at.z = 3.0f;
  close.high = 5.0f;
  Settle(camera, {close}, 3.0f);
  const float after =
      (camera.camera().position.y - camera.camera().target.y) / Behind(camera);
  EXPECT_GT(after, before + 0.1f);
}

TEST(ClearFor, MeetsAHouseTurnedAsItStands) {
  nanommo::Bulk bulk = {
      .at = {0.0f, 0.0f, 10.0f}, .half_x = 4.0f, .half_z = 1.0f, .high = 4.0f};
  const Vector3 from = {0.0f, 1.0f, 0.0f};
  const Vector3 south = {0.0f, 0.0f, 1.0f};
  const auto clear = [&] {
    const std::vector<nanommo::Bulk> bulks = {bulk};
    return nanommo::ClearFor(from, south, 20.0f, bulks);
  };
  EXPECT_FLOAT_EQ(clear(), 9.0f);
  bulk.right = {0.0f, 0.0f, 1.0f};
  EXPECT_FLOAT_EQ(clear(), 6.0f);
  bulk.low = 2.0f;
  EXPECT_FLOAT_EQ(clear(), 20.0f) << "it passes under";
  bulk.low = 0.0f;
  bulk.at.x = 2.0f;
  EXPECT_FLOAT_EQ(clear(), 20.0f) << "it passes beside";
}

TEST(FollowCamera, SeesThePlayerFromEachPlaceInTheFilesTown) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  std::vector<nanommo::Bulk> bulks = nanommo::BulksOf(
      nanommo::PlaceBuildings(terrain, nanommo::LandOf(world, 0).town()));
  ASSERT_GE(bulks.size(), 40u);
  std::ranges::copy(nanommo::WallBulks(terrain), std::back_inserter(bulks));
  int hidden = 0;
  int places = 0;
  for (float x = -24.0f; x <= 24.0f; x += 4.0f) {
    for (float z = -24.0f; z <= 24.0f; z += 4.0f) {
      if (!terrain.Walkable(x, z)) {
        continue;
      }
      nanommo::FollowCamera camera;
      for (int step = 0; step < 240; ++step) {
        camera.Update({x, terrain.Height(x, z), z}, 0.0f, 0.0f, 0.0f, terrain,
                      bulks, 1.0f / 60.0f);
      }
      const Vector3 target = camera.camera().target;
      const float away = Behind(camera);
      const Vector3 way =
          Vector3Normalize(Vector3Subtract(camera.camera().position, target));
      ++places;
      hidden += nanommo::ClearFor(target, way, away, bulks) < away - 0.01f;
    }
  }
  EXPECT_GT(places, 60);
  EXPECT_LE(hidden, places / 20);
}

TEST(FollowCamera, StaysInFrontOfTheTownsWall) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const std::vector<nanommo::Bulk> wall = nanommo::WallBulks(terrain);
  ASSERT_GE(wall.size(), 80u);
  EXPECT_FLOAT_EQ(terrain.wall_height(), 5.7f);
  int places = 0;
  for (float yaw = 0.3f; yaw < 6.2f; yaw += 0.2f) {
    const float x = std::sin(yaw);
    const float z = std::cos(yaw);
    const float edge = terrain.TownEdge(x, z);
    if (!terrain.InTheWall(edge * x, edge * z)) {
      continue;
    }
    for (const float in : {2.0f, 4.0f}) {
      const Vector3 player = {(edge - in) * x,
                              terrain.Height((edge - in) * x, (edge - in) * z),
                              (edge - in) * z};
      nanommo::FollowCamera camera;
      camera.Update(player, yaw, 0.0f, 0.0f, terrain, wall, 1.0f / 60.0f);
      for (int step = 0; step < 240; ++step) {
        camera.Update(player, 0.0f, 0.0f, 0.0f, terrain, wall, 1.0f / 60.0f);
      }
      const Vector3 target = camera.camera().target;
      const float away = Behind(camera);
      const Vector3 way =
          Vector3Normalize(Vector3Subtract(camera.camera().position, target));
      EXPECT_GE(nanommo::ClearFor(target, way, away, wall), away - 0.01f)
          << yaw << ", " << in << " m in";
      ++places;
    }
  }
  EXPECT_GT(places, 40);
}

namespace nanommo {
namespace {

Terrain Candlemere() {
  const world::World world = *ReadWorld(NANOMMO_CONTENT);
  const int land = LandNamed("Candlemere");
  return {1 + Lands()[land].seed, ShapeOf(world, land)};
}

TEST(FollowCamera, StaysOnThePlayersSideOfWallsAndCeilings) {
  const Terrain castle = Candlemere();
  const Storeys& storeys = *castle.storeys();
  int looked = 0;
  float nearest = FollowCamera::kFarthest;
  for (const int storey : storeys.storeys()) {
    const Storeys::Bounds in = storeys.BoundsOf(storey);
    for (float z = in.z0 + 1.0f; z < in.z1; z += 7.3f) {
      for (float x = in.x0 + 1.0f; x < in.x1; x += 7.3f) {
        const Position at{.x = x, .z = z, .storey = storey};
        if (!castle.Walkable(at)) {
          continue;
        }
        const float height = castle.Height(at);
        FollowCamera camera;
        for (int frame = 0; frame < 40; ++frame) {
          camera.Update({x, height, z}, 0.16f, 0.0f, 0.0f, castle, {}, 0.016f);
          const Vector3 eye = camera.camera().position;
          const Vector3 chest = camera.camera().target;
          ASSERT_GE(storeys.Clear({chest.x, chest.y, chest.z},
                                  {eye.x, eye.y, eye.z}, 0.0f),
                    1.0f)
              << x << ", " << z << " on " << storey;
          nearest = std::min(nearest, camera.distance());
          ++looked;
        }
      }
    }
  }
  EXPECT_GT(looked, 2000);
  EXPECT_LT(nearest, 3.0f);
}

TEST(FollowCamera, GoesBackOutOnceThereIsRoom) {
  const Terrain castle = Candlemere();
  const Terrain flat;
  FollowCamera outside;
  outside.Update({0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f, flat, {}, 1.0f);
  const float wanted = outside.distance();

  const Storeys::Bounds in = castle.storeys()->BoundsOf(-1);
  FollowCamera camera;
  float inside = wanted;
  for (float x = in.x0; x < in.x1; x += 0.5f) {
    const Position at{.x = x, .z = (in.z0 + in.z1) / 2.0f, .storey = -1};
    if (castle.Walkable(at)) {
      camera.Update({x, castle.Height(at), at.z.metres()}, 0.0f, 0.0f, 0.0f,
                    castle, {}, 0.1f);
      inside = std::min(inside, camera.distance());
    }
  }
  EXPECT_LT(inside, 0.8f * wanted);
  const float ground = castle.Height(0.0f, 10.0f);
  for (int frame = 0; frame < 200; ++frame) {
    camera.Update({0.0f, ground, 10.0f}, 0.0f, 0.0f, 0.0f, castle, {}, 0.016f);
  }
  EXPECT_NEAR(camera.distance(), wanted, 0.05f);
}

}  // namespace
}  // namespace nanommo
