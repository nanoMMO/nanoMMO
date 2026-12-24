#include "client/scenery/doors.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/scenery/buildings.h"
#include "client/scenery/houses.h"
#include "common/content/world.h"
#include "common/terrain/house_rooms.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Doors;
using nanommo::HouseRoom;
using nanommo::HungDoor;
using nanommo::Passer;

constexpr float kFrame = 1.0f / 60.0f;

HungDoor Hung() {
  return {.foot = {0.0f, 1.0f, 0.0f},
          .head = {0.1f, 3.0f, 0.0f},
          .across = {1.0f, 0.0f, 0.0f},
          .inward = {0.0f, 0.0f, 1.0f},
          .wide = 0.9f};
}

float After(float seconds, std::span<const Passer> passers,
            float angle = 0.0f) {
  for (float at = 0.0f; at < seconds; at += kFrame) {
    angle = Swung(Hung(), angle, passers, kFrame);
  }
  return angle;
}

struct House {
  HouseRoom room;
  HungDoor door;
};

const nanommo::Terrain& Town() {
  static const nanommo::Terrain town(
      1, nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  return town;
}

const std::vector<House>& Houses() {
  static const auto* const kHouses = [] {
    auto* houses = new std::vector<House>();
    const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    for (const nanommo::Placed& placed :
         nanommo::PlaceBuildings(Town(), nanommo::LandOf(world, 0).town())) {
      const Vector3& at = placed.frame.origin;
      const int room = Town().RoomWith(at.x, at.z);
      if (placed.building.has_house() && room >= 0) {
        const nanommo::BuiltParts parts = nanommo::BuildHouse(placed, 0.0f);
        EXPECT_EQ(parts.doors.size(), 1u);
        houses->push_back({Town().rooms()[room], parts.doors.at(0)});
      }
    }
    return houses;
  }();
  return *kHouses;
}

}  // namespace

TEST(Doors, OpenForSomeoneCloseByAndShutBehindThem) {
  const std::array near = {Passer{.at = {0.4f, 1.0f, -2.0f}}};
  const std::array away = {Passer{.at = {0.4f, 1.0f, -4.0f}}};
  EXPECT_GT(After(0.4f, near), 0.9f * Doors::kOpen);
  EXPECT_EQ(After(2.0f, away), 0.0f);
  EXPECT_EQ(After(3.0f, away, Doors::kOpen), 0.0f);
}

TEST(Doors, StayShutByAnNpcThatStandsThereAndByAPlayerOnTheRoof) {
  const std::array stands = {Passer{.at = {0.4f, 1.0f, -2.0f}, .opens = false}};
  const std::array over = {Passer{.at = {0.4f, 7.0f, -1.0f}}};
  EXPECT_EQ(After(2.0f, stands), 0.0f);
  EXPECT_EQ(After(2.0f, over), 0.0f);
}

TEST(Doors, StopShortOfABodyOnBothSides) {
  const HungDoor door = Hung();
  const auto clear_of = [&](float angle, Vector3 body) {
    const Vector3 leaf = {std::cos(angle), 0.0f, std::sin(angle)};
    const Vector3 from = Vector3Subtract(body, door.foot);
    const float along =
        std::clamp(Vector3DotProduct(from, leaf), 0.0f, door.wide);
    return Vector3Distance(from, Vector3Scale(leaf, along));
  };
  const std::array behind = {Passer{.at = {0.5f, 1.0f, 0.6f}}};
  const float opened = After(3.0f, behind);
  EXPECT_GT(opened, 0.1f);
  EXPECT_GT(clear_of(opened, behind[0].at), 0.29f);
  const std::array within = {Passer{.at = {0.6f, 1.0f, 0.1f}, .opens = false}};
  const float held = After(3.0f, within, Doors::kOpen);
  EXPECT_LT(held, Doors::kOpen);
  EXPECT_GT(clear_of(held, within[0].at), 0.29f);
}

TEST(Doors, GiveWayToAMonsterThatWalksThrough) {
  const HungDoor door = Hung();
  float angle = 0.0f;
  for (float ahead = -0.8f; ahead < 1.4f; ahead += 0.02f) {
    const std::array walks = {
        Passer{.at = {0.45f, 1.0f, ahead}, .opens = false}};
    angle = Swung(door, angle, walks, kFrame);
    const float across = std::clamp(
        0.45f * std::cos(angle) + ahead * std::sin(angle), 0.0f, door.wide);
    EXPECT_GT(std::hypot(0.45f - across * std::cos(angle),
                         ahead - across * std::sin(angle)),
              0.29f)
        << ahead << " at " << angle;
  }
}

TEST(Doors, TurnRoundTheHingeAndKeepTheirHeight) {
  const HungDoor door = Hung();
  for (const float up : {0.0f, 0.5f, 1.0f}) {
    const Vector3 hinge = Vector3Lerp(door.foot, door.head, up);
    const Vector3 latch =
        Vector3Add(hinge, Vector3Scale(door.across, door.wide));
    for (const float angle : {0.0f, 0.7f, Doors::kOpen}) {
      EXPECT_LT(Vector3Distance(Turned(door, hinge, angle), hinge), 1e-4f);
      const Vector3 turned = Turned(door, latch, angle);
      EXPECT_FLOAT_EQ(turned.y, latch.y);
      EXPECT_NEAR(Vector3Distance(turned, hinge), door.wide, 1e-4f);
    }
  }
  const Vector3 latch = Vector3Add(door.foot, door.across);
  EXPECT_NEAR(Turned(door, latch, PI / 2.0f).z, 1.0f, 1e-4f);
}

TEST(Doors, HangInTheDoorwaysThatPlayersWalkThrough) {
  ASSERT_GE(Houses().size(), 30u);
  for (const auto& [room, door] : Houses()) {
    const Vector3 middle =
        Vector3Add(door.foot, Vector3Scale(door.across, door.wide / 2.0f));
    const auto [across, ahead] = room.From(middle.x, middle.z);
    EXPECT_NEAR(across, room.door, 0.05f);
    EXPECT_NEAR(ahead, room.half_z - HouseRoom::kWall / 2.0f, 0.08f);
    EXPECT_NEAR(door.foot.y, room.level, 0.06f);
    EXPECT_NEAR(door.wide, 2.0f * room.opening, 0.06f);
    EXPECT_GT(door.head.y, room.level + room.lintel - 0.05f);
  }
}

TEST(Doors, SwingClearOfTheJambsAndTheSideWalls) {
  constexpr float kClearance = 0.02f;
  for (const auto& [room, door] : Houses()) {
    for (float angle = 0.0f; angle <= Doors::kOpen; angle += 0.1f) {
      for (const nanommo::Face& face : door.faces) {
        for (const Vector3& corner : {face.a, face.b, face.c}) {
          const Vector3 at = Turned(door, corner, angle);
          const Vector3 hinge =
              Vector3Lerp(door.foot, door.head,
                          (at.y - door.foot.y) / (door.head.y - door.foot.y));
          const Vector3 from = Vector3Subtract(at, hinge);
          const float along = Vector3DotProduct(from, door.across);
          if (Vector3DotProduct(from, door.inward) < HouseRoom::kWall) {
            ASSERT_GT(along, -kClearance)
                << room.x << ", " << room.z << " at " << angle;
            ASSERT_LT(along, door.wide + kClearance)
                << room.x << ", " << room.z << " at " << angle;
          }
          ASSERT_LT(std::abs(room.From(at.x, at.z).first),
                    room.half_x - HouseRoom::kWall)
              << room.x << ", " << room.z << " at " << angle;
        }
      }
    }
  }
}
