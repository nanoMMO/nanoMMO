#include "client/render/camera.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/render/parting.h"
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

struct House {
  std::vector<nanommo::Face> faces;
  BoundingBox box;
};

House Built(const std::vector<nanommo::Face>& faces) {
  House house = {.faces = faces, .box = {faces[0].a, faces[0].a}};
  for (const nanommo::Face& face : faces) {
    for (const Vector3& corner : {face.a, face.b, face.c}) {
      house.box.min = Vector3Min(house.box.min, corner);
      house.box.max = Vector3Max(house.box.max, corner);
    }
  }
  return house;
}

struct Between {
  bool covered = false;
  float left = 0.0f;
};

Between BetweenThem(const Camera3D& camera, const std::vector<House>& houses) {
  const nanommo::Parting parting(camera);
  const Vector3 toward = Vector3Subtract(camera.target, camera.position);
  const Ray ray = {camera.position, Vector3Normalize(toward)};
  Between between;
  for (const House& house : houses) {
    if (!GetRayCollisionBox(ray, house.box).hit) {
      continue;
    }
    for (const nanommo::Face& face : house.faces) {
      const RayCollision hit =
          GetRayCollisionTriangle(ray, face.a, face.b, face.c);
      if (hit.hit && hit.distance < Vector3Length(toward) &&
          Vector3DotProduct(hit.normal, ray.direction) < 0.0f) {
        between.covered = true;
        between.left =
            std::max(between.left,
                     parting.Left(hit.point, nanommo::Parting::Of::kBuilt));
      }
    }
  }
  return between;
}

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

TEST(ClearFor, KeepsFurtherFromAWallBesideItFurtherOut) {
  const nanommo::Bulk house = {.at = {2.15f, 0.0f, -10.0f},
                               .half_x = 2.0f,
                               .half_z = 9.0f,
                               .low = 0.0f,
                               .high = 6.0f};
  const auto clear = [&house](float spread) {
    return nanommo::ClearFor({0.0f, 1.2f, 0.0f}, {0.0f, 0.0f, -1.0f}, 15.0f,
                             {&house, 1}, -1, spread);
  };
  EXPECT_FLOAT_EQ(clear(0.0f), 15.0f);
  EXPECT_NEAR(clear(0.02f), 7.5f, 0.01f);
  EXPECT_FLOAT_EQ(clear(0.005f), 15.0f);
}

TEST(ClearFor, MeetsTheSlopeOfARoof) {
  nanommo::Bulk roof = {.at = {0.0f, 0.0f, 10.0f},
                        .half_x = 4.0f,
                        .half_z = 3.0f,
                        .low = 2.0f,
                        .high = 8.0f,
                        .lean_z = 3.0f};
  const auto clear = [&](Vector3 from, Vector3 way) {
    return nanommo::ClearFor(from, way, 20.0f, {&roof, 1});
  };
  const Vector3 south = {0.0f, 0.0f, 1.0f};
  EXPECT_NEAR(clear({0.0f, 2.01f, 0.0f}, south), 7.0f, 0.01f);
  EXPECT_NEAR(clear({0.0f, 5.0f, 0.0f}, south), 8.5f, 0.01f);
  EXPECT_NEAR(clear({0.0f, 7.9f, 0.0f}, south), 9.95f, 0.01f);
  EXPECT_FLOAT_EQ(clear({0.0f, 8.1f, 0.0f}, south), 20.0f);
  EXPECT_FLOAT_EQ(clear({3.9f, 7.9f, 0.0f}, south), 9.95f);
  roof.lean_x = 4.0f;
  EXPECT_FLOAT_EQ(clear({3.9f, 7.9f, 0.0f}, south), 20.0f);
}

TEST(ClearFor, GoesThroughTheHouseThatThePlayerIsIn) {
  const std::vector<nanommo::Bulk> bulks = {
      {.half_x = 2.0f, .half_z = 2.0f, .high = 6.0f, .room = 3},
      {.at = {0.0f, 0.0f, 10.0f},
       .half_x = 2.0f,
       .half_z = 2.0f,
       .high = 6.0f}};
  const Vector3 chest = {0.0f, 1.4f, 0.0f};
  const Vector3 south = {0.0f, 0.0f, 1.0f};
  EXPECT_FLOAT_EQ(nanommo::ClearFor(chest, south, 20.0f, bulks), 0.0f);
  EXPECT_FLOAT_EQ(nanommo::ClearFor(chest, south, 20.0f, bulks, 3), 8.0f);
}

TEST(FollowCamera, KeepsItsDistanceToAPlayerInARoom) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const std::vector<nanommo::Bulk> bulks = nanommo::BulksOf(
      terrain,
      nanommo::PlaceBuildings(terrain, nanommo::LandOf(world, 0).town()));
  int free = 0;
  for (int k = 0; k < static_cast<int>(terrain.rooms().size()); ++k) {
    const nanommo::HouseRoom& room = terrain.rooms()[k];
    nanommo::FollowCamera camera;
    camera.Face(room.yaw + PI);
    for (int frame = 0; frame < 240; ++frame) {
      camera.Update({room.x, room.level, room.z}, 0.0f, 0.0f, 0.0f, terrain,
                    bulks, 1.0f / 60.0f, k);
    }
    free += camera.distance() > 6.0f ? 1 : 0;
  }
  EXPECT_GE(free, 24);
}

TEST(FollowCamera, SeesThePlayerFromEachPlaceInTheFilesTown) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  std::vector<nanommo::Bulk> bulks = nanommo::BulksOf(
      terrain,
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

TEST(FollowCamera, StaysOutOfRoofsThatEndUnderTheTopsOfTheirFootprints) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const nanommo::world::Town town = nanommo::LandOf(world, 0).town();
  std::vector<nanommo::Bulk> bulks =
      nanommo::BulksOf(terrain, nanommo::PlaceBuildings(terrain, town));
  std::ranges::copy(nanommo::WallBulks(terrain), std::back_inserter(bulks));
  constexpr float kHigh = 1000.0f;
  int closed = 0;
  for (const nanommo::Bulk& bulk : bulks) {
    const auto room = terrain.RoomAt(0, bulk.at.x, bulk.at.z, kHigh);
    ASSERT_TRUE(room);
    if (!room->carries) {
      EXPECT_GE(room->under, bulk.high - 0.01f)
          << bulk.at.x << " " << bulk.at.z;
      ++closed;
    }
  }
  EXPECT_GT(closed, 40);
}

TEST(FollowCamera, LooksThroughWhatItDoesNotMoveInFrontOf) {
  using Of = nanommo::Parting::Of;
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const nanommo::world::Town town = nanommo::LandOf(world, 0).town();
  const std::vector<nanommo::Placed> placed =
      nanommo::PlaceBuildings(terrain, town);
  const nanommo::Townscape raised = nanommo::RaiseTown(terrain, placed, town);
  int furniture = 0;
  for (std::size_t k = 0; k < placed.size(); ++k) {
    const bool solid = !nanommo::BulksOf(terrain, {placed[k]}).empty();
    const auto gives = raised.pieces[k].gives;
    EXPECT_EQ(gives == Of::kBuilt, solid) << k;
    EXPECT_EQ(gives == Of::kLeaves, placed[k].building.has_tree()) << k;
    furniture += gives == Of::kFurniture ? 1 : 0;
  }
  EXPECT_GT(furniture, 20);
}

TEST(FollowCamera, SeesThePlayerPastTheRoofsOfTheTown) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const nanommo::world::Town town = nanommo::LandOf(world, 0).town();
  const std::vector<nanommo::Placed> placed =
      nanommo::PlaceBuildings(terrain, town);
  std::vector<nanommo::Bulk> bulks = nanommo::BulksOf(terrain, placed);
  std::ranges::copy(nanommo::WallBulks(terrain), std::back_inserter(bulks));
  const nanommo::Townscape raised = nanommo::RaiseTown(terrain, placed, town);
  std::vector<House> houses;
  for (std::size_t k = 0; k < placed.size(); ++k) {
    if (placed[k].building.has_house() || placed[k].building.has_tower() ||
        placed[k].building.has_clock_tower()) {
      houses.push_back(Built(raised.pieces[k].parts.solid));
    }
  }
  ASSERT_GE(houses.size(), 20u);
  int places = 0;
  int covered = 0;
  int hidden = 0;
  for (const float distance : {10.0f, 18.0f, 32.0f}) {
    for (float yaw = 0.0f; yaw < 6.2f; yaw += 0.7f) {
      for (float x = -24.0f; x <= 24.0f; x += 3.0f) {
        for (float z = -24.0f; z <= 24.0f; z += 3.0f) {
          if (!terrain.Walkable(x, z)) {
            continue;
          }
          const Vector3 player = {x, terrain.Height(x, z), z};
          nanommo::FollowCamera camera;
          camera.Update(player, yaw, 12.0f * DEG2RAD, 1.0f - distance / 15.0f,
                        terrain, bulks, 1.0f / 60.0f);
          for (int step = 0; step < 90; ++step) {
            camera.Update(player, 0.0f, 0.0f, 0.0f, terrain, bulks,
                          1.0f / 30.0f);
          }
          ++places;
          const Between between = BetweenThem(camera.camera(), houses);
          covered += between.covered;
          hidden += between.left > 0.5f;
        }
      }
    }
  }
  EXPECT_GT(places, 2000);
  EXPECT_LE(covered, places / 15);
  EXPECT_LE(hidden, places / 50);
}

TEST(FollowCamera, SeesThePlayerOverTheCrestsOfHills) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  constexpr int kAshlands = 1;
  const nanommo::Terrain terrain(nanommo::LandOf(world, kAshlands).seed() + 1,
                                 nanommo::ShapeOf(world, kAshlands));
  const auto seen = [&terrain](Vector3 eye, Vector3 head) {
    constexpr int kSteps = 60;
    return std::ranges::all_of(std::views::iota(1, kSteps), [&](int step) {
      const Vector3 at = Vector3Lerp(
          eye, head, static_cast<float>(step) / static_cast<float>(kSteps));
      return terrain.Height(at.x, at.z) < at.y;
    });
  };
  const nanommo::Place middle = terrain.middle();
  const int across = static_cast<int>(terrain.half_size() / 24.0f);
  int places = 0;
  int hidden = 0;
  for (int i = -across; i <= across; ++i) {
    for (int j = -across; j <= across; ++j) {
      const float x = middle.x + 24.0f * static_cast<float>(i);
      const float z = middle.z + 24.0f * static_cast<float>(j);
      if (!terrain.Walkable(x, z)) {
        continue;
      }
      const Vector3 player = {x, terrain.Height(x, z), z};
      for (const float yaw : {0.0f, 90.0f, 180.0f, 270.0f}) {
        nanommo::FollowCamera camera;
        camera.Face(yaw * DEG2RAD);
        for (int step = 0; step < 60; ++step) {
          camera.Update(player, 0.0f, 0.0f, 0.0f, terrain, {}, 1.0f / 30.0f);
        }
        ++places;
        hidden += !seen(camera.camera().position,
                        Vector3Add(player, {0.0f, 1.7f, 0.0f}));
      }
    }
  }
  EXPECT_GT(places, 500);
  EXPECT_EQ(hidden, 0);
}

TEST(FollowCamera, SeesThePlayerUnderTheClockTower) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const nanommo::world::Town town = nanommo::LandOf(world, 0).town();
  const std::vector<nanommo::Placed> placed =
      nanommo::PlaceBuildings(terrain, town);
  std::vector<nanommo::Bulk> bulks = nanommo::BulksOf(terrain, placed);
  std::ranges::copy(nanommo::WallBulks(terrain), std::back_inserter(bulks));
  const auto tower =
      std::ranges::find_if(placed, [](const nanommo::Placed& each) {
        return each.building.has_clock_tower();
      });
  ASSERT_NE(tower, placed.end());
  const nanommo::Townscape raised = nanommo::RaiseTown(terrain, placed, town);
  std::vector<House> houses;
  for (std::size_t k = 0; k < placed.size(); ++k) {
    if (placed[k].building.has_house() || placed[k].building.has_tower() ||
        placed[k].building.has_clock_tower()) {
      houses.push_back(Built(raised.pieces[k].parts.solid));
    }
  }
  const float x = tower->building.x();
  const float z = tower->building.z();
  const Vector3 player = {x, terrain.Height(x, z), z};
  for (float yaw = 0.0f; yaw < 6.2f; yaw += 0.35f) {
    nanommo::FollowCamera camera;
    camera.Update(player, yaw, 0.0f, 0.0f, terrain, bulks, 1.0f / 60.0f);
    for (int step = 0; step < 120; ++step) {
      camera.Update(player, 0.0f, 0.0f, 0.0f, terrain, bulks, 1.0f / 30.0f);
    }
    EXPECT_GE(Behind(camera), 1.0f) << yaw;
    EXPECT_LT(BetweenThem(camera.camera(), houses).left, 0.5f) << yaw;
  }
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

TEST(FollowCamera, StaysOutOfTheWallAtThePlayersBack) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  std::vector<nanommo::Bulk> bulks = nanommo::BulksOf(
      terrain,
      nanommo::PlaceBuildings(terrain, nanommo::LandOf(world, 0).town()));
  std::ranges::copy(nanommo::WallBulks(terrain), std::back_inserter(bulks));
  constexpr float kPace = 0.05f;
  int pressed = 0;
  int shown = 0;
  for (float yaw = 0.05f; yaw < 6.25f; yaw += 0.1f) {
    const Vector3 way = {std::sin(yaw), 0.0f, std::cos(yaw)};
    for (const float from : {6.0f, 14.0f, 22.0f}) {
      float out = from;
      while (terrain.Walkable((out + kPace) * way.x, (out + kPace) * way.z)) {
        out += kPace;
      }
      const float x = out * way.x;
      const float z = out * way.z;
      const Vector3 player = {x, terrain.Height(x, z), z};
      if (out > 60.0f || !terrain.Walkable(x, z)) {
        continue;
      }
      nanommo::FollowCamera camera;
      camera.Update(player, yaw, 0.0f, 0.0f, terrain, bulks, 1.0f / 60.0f);
      for (int step = 0; step < 240; ++step) {
        camera.Update(player, 0.0f, 0.0f, 0.0f, terrain, bulks, 1.0f / 60.0f);
      }
      const Vector3 eye = camera.camera().position;
      const Vector3 target = Vector3Add(player, {0.0f, 1.2f, 0.0f});
      const Vector3 back = Vector3Subtract(eye, target);
      const float away = Vector3Length(back);
      const float clear =
          nanommo::ClearFor(target, Vector3Normalize(back), away, bulks);
      EXPECT_GE(clear, away - 0.01f) << x << ", " << z;
      const Vector3 sight = Vector3Subtract(camera.camera().target, eye);
      EXPECT_LT(Vector3Angle(sight, Vector3Negate(back)), 14.5f * DEG2RAD)
          << x << ", " << z;
      pressed += nanommo::ClearFor(target, way, 1.0f, bulks) < 1.0f ? 1 : 0;
      shown += away > 1.1f ? 1 : 0;
    }
  }
  EXPECT_GT(pressed, 40);
  EXPECT_GT(shown, 100);
}

TEST(FollowCamera, ComesBackOutAsSoonAsAWallIsGone) {
  constexpr float kFrame = 1.0f / 60.0f;
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const float ground = terrain.Height(0.0f, 0.0f);
  const Vector3 player = {0.0f, ground, 0.0f};
  const nanommo::Bulk wall = {.at = {0.0f, ground, 1.1f},
                              .half_x = 4.0f,
                              .half_z = 1.0f,
                              .low = ground - 1.0f,
                              .high = ground + 9.0f};
  const nanommo::Bulk roof = {.at = {0.0f, ground, -3.0f},
                              .half_x = 4.0f,
                              .half_z = 4.0f,
                              .low = ground + 3.0f,
                              .high = ground + 9.0f};
  nanommo::FollowCamera camera;
  const auto stand = [&](float seconds, const std::vector<nanommo::Bulk>& by) {
    for (float time = 0.0f; time < seconds; time += kFrame) {
      camera.Update(player, 0.0f, 0.0f, 0.0f, terrain, by, kFrame);
    }
  };
  stand(0.7f * nanommo::FollowCamera::kHolds, {wall, roof});
  EXPECT_LT(camera.distance(), 0.15f);
  stand(0.2f, {});
  EXPECT_GT(camera.distance(), 0.7f);
  stand(3.0f, {});
  EXPECT_GT(camera.distance(), 10.0f);
}

TEST(FollowCamera, ComesInBeforeTheCornerOfAHouseItPasses) {
  constexpr float kFrame = 1.0f / 60.0f;
  constexpr float kRuns = 5.0f;
  const nanommo::Terrain terrain;
  const std::vector<nanommo::Bulk> houses = {kHouse};
  nanommo::FollowCamera camera;
  const auto inside = [&](Vector3 player) {
    const Vector3 chest = Vector3Add(player, {0.0f, 1.2f, 0.0f});
    const Vector3 off = Vector3Subtract(camera.camera().position, chest);
    const float away = Vector3Length(off);
    return away - nanommo::ClearFor(chest, Vector3Scale(off, 1.0f / away), away,
                                    houses);
  };
  float deepest = 0.0f;
  float nearest = 100.0f;
  for (int frame = -240; frame < 120; ++frame) {
    const float x = kRuns * kFrame * static_cast<float>(std::max(frame, 0));
    const Vector3 player = {-8.0f + x, 0.0f, 0.0f};
    camera.Update(player, 0.0f, 0.0f, 0.0f, terrain, houses, kFrame);
    deepest = std::max(deepest, inside(player));
    nearest = std::min(nearest, camera.distance());
  }
  EXPECT_LT(nearest, 6.5f);
  EXPECT_LT(deepest, 0.05f);
}

TEST(FollowCamera, ComesInBeforeTheCornerOfAHouseItTurnsTo) {
  constexpr float kFrame = 1.0f / 60.0f;
  const nanommo::Terrain terrain;
  const std::vector<nanommo::Bulk> houses = {kHouse};
  const Vector3 chest = {0.0f, 1.2f, 0.0f};
  nanommo::FollowCamera camera;
  camera.Update({}, -90.0f * DEG2RAD, 0.0f, 0.0f, terrain, houses, kFrame);
  float deepest = 0.0f;
  for (int frame = -240; frame < 90; ++frame) {
    const float turn = frame < 0 ? 0.0f : 60.0f * DEG2RAD * kFrame;
    camera.Update({}, turn, 0.0f, 0.0f, terrain, houses, kFrame);
    const Vector3 off = Vector3Subtract(camera.camera().position, chest);
    const float away = Vector3Length(off);
    deepest = std::max(
        deepest, away - nanommo::ClearFor(chest, Vector3Scale(off, 1.0f / away),
                                          away, houses));
  }
  EXPECT_LT(camera.distance(), 6.5f);
  EXPECT_LT(deepest, 0.05f);
}

TEST(FollowCamera, GoesBackOutSlowlyWithTheNextHouseInTheWay) {
  constexpr float kFrame = 1.0f / 60.0f;
  nanommo::Bulk next = kHouse;
  next.at.z = 13.0f;
  nanommo::Bulk close = kHouse;
  close.at.z = 5.0f;
  nanommo::FollowCamera camera;
  Settle(camera, {close}, 1.0f);
  const float squeezed = Behind(camera);
  while (Behind(camera) < squeezed + 0.3f) {
    Settle(camera, {}, 0.5f * kFrame);
  }
  float fastest = 0.0f;
  for (int frame = 0; frame < 120; ++frame) {
    const float was = Behind(camera);
    Settle(camera, {next}, 0.5f * kFrame);
    fastest = std::max(fastest, (Behind(camera) - was) / kFrame);
  }
  EXPECT_GT(Behind(camera), 9.0f);
  EXPECT_LT(fastest, 12.0f);
}

TEST(FollowCamera, WaitsLessTheNearerItIs) {
  constexpr float kFrame = 1.0f / 60.0f;
  const auto waits = [](float distance) {
    nanommo::Bulk house = kHouse;
    nanommo::FollowCamera camera;
    for (float off = 3.0f; off > 0.0f; off -= 6.0f * kFrame) {
      house.at.z = distance + off + house.half_z;
      Settle(camera, {house}, 0.5f * kFrame);
    }
    float waited = 0.0f;
    float was = 0.0f;
    do {
      was = Behind(camera);
      Settle(camera, {}, 0.5f * kFrame);
      waited += kFrame;
    } while (Behind(camera) <= was);
    return waited;
  };
  EXPECT_LT(waits(3.0f), 0.8f * waits(9.0f));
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
    const Storeys::Bounds in = castle.castle()->BoundsOf(storey);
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

TEST(FollowCamera, LooksFromHigherBetweenWallsUnderACeiling) {
  const int land = LandNamed("Crypt");
  const Terrain crypt(1 + Lands()[land].seed,
                      ShapeOf(*ReadWorld(NANOMMO_CONTENT), land));
  int looked = 0;
  int close = 0;
  for (float z = -84.6f; z < -44.0f; z += 6.0f) {
    for (float x = -30.0f; x < 34.0f; x += 6.0f) {
      for (int k = 0; k < 8; ++k) {
        FollowCamera camera;
        for (int frame = 0; frame < 90; ++frame) {
          camera.Update({x, crypt.Height(x, z), z},
                        frame == 0 ? 0.785f * static_cast<float>(k) : 0.0f,
                        0.0f, 0.0f, crypt, {}, 0.033f);
        }
        ++looked;
        close += camera.distance() < 3.4f ? 1 : 0;
      }
    }
  }
  EXPECT_GT(looked, 500);
  EXPECT_LT(close, looked / 20);
}

TEST(FollowCamera, StaysLevelOverAJumpAndFollowsAFall) {
  const nanommo::Terrain flat;
  nanommo::FollowCamera camera;
  constexpr float kStep = 1.0f / 60.0f;
  const auto target = [&](float y, std::optional<float> aloft) {
    camera.set_aloft(aloft);
    camera.Update({0.0f, y, 0.0f}, 0.0f, 0.0f, 0.0f, flat, {}, kStep);
    return camera.camera().target.y;
  };
  const float level = target(3.0f, std::nullopt);
  for (float t = 0.0f; t < 0.7f; t += kStep) {
    const float up = 9.4f * t * (0.7f - t);
    EXPECT_NEAR(target(3.0f + up, up), level, 0.001f);
  }
  for (float t = 0.0f; t < 1.0f; t += kStep) {
    target(3.0f - 2.0f * t, 2.0f - 2.0f * t);
  }
  EXPECT_LT(target(1.0f, std::nullopt), level - 1.0f);
}

TEST(FollowCamera, GoesBackOutOnceThereIsRoom) {
  const Terrain castle = Candlemere();
  const Terrain flat;
  FollowCamera outside;
  outside.Update({0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f, flat, {}, 1.0f);
  const float wanted = outside.distance();

  const Storeys::Bounds in = castle.castle()->BoundsOf(-1);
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

TEST(FollowCamera, GoesUnderWithADiverAndComesUpAgain) {
  const nanommo::Terrain terrain(
      1 + nanommo::Lands()[0].seed,
      nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  constexpr float kStep = 1.0f / 60.0f;
  nanommo::FollowCamera camera;
  int crossings = 0;
  bool under = false;
  const auto settle = [&](float dive) {
    camera.set_dive(dive);
    for (float at = 0.0f; at < 4.0f; at += kStep) {
      camera.Update({-53.0f, -1.3f - dive, 20.0f}, 0.0f, 0.0f, 0.0f, terrain,
                    {}, kStep);
      crossings +=
          std::exchange(under, camera.camera().position.y < 0.0f) != under;
    }
    return camera.camera().position;
  };
  EXPECT_GT(settle(0.0f).y, 0.5f);
  EXPECT_GT(settle(0.7f).y, 0.5f);
  EXPECT_EQ(crossings, 0);
  const Vector3 dived = settle(1.1f);
  EXPECT_LT(dived.y, -0.5f);
  EXPECT_GT(dived.y, terrain.Height(dived.x, dived.z) + 0.3f);
  EXPECT_LT(settle(0.7f).y, -0.5f);
  EXPECT_EQ(crossings, 1);
  EXPECT_GT(settle(0.2f).y, 0.5f);
  EXPECT_EQ(crossings, 2);
}
