#include "client/render/house_cut.h"

#include <raylib.h>
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/house_rooms.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::HouseCut;
using nanommo::HousePart;
using nanommo::HouseRoom;

const nanommo::Terrain& Town() {
  static const nanommo::Terrain town(
      1, nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  return town;
}

Vector3 In(const HouseRoom& room, float across, float ahead, float up) {
  const auto [x, z] = room.At(across, ahead);
  return {x, room.level + up, z};
}

void Wait(HouseCut& cut, Vector3 chest, Vector3 eye, float seconds) {
  for (float at = 0.0f; at < seconds; at += 1.0f / 60.0f) {
    cut.Update(chest, eye, Town(), 1.0f / 60.0f);
  }
}

}  // namespace

TEST(HouseCut, LeavesOutWhatIsBetweenTheCameraAndTheRoom) {
  const HouseRoom& room = Town().rooms().front();
  HouseCut cut;
  Wait(cut, In(room, 0.0f, 0.0f, 1.4f), In(room, 0.0f, 12.0f, 6.0f), 1.0f);
  EXPECT_EQ(cut.inside(), 0);
  EXPECT_EQ(cut.Left(HousePart::kShell), 0.0f);
  EXPECT_EQ(cut.Left(HousePart::kFront), 0.0f);
  EXPECT_EQ(cut.Left(HousePart::kCeiling), 0.0f);
  EXPECT_EQ(cut.Left(HousePart::kBack), 1.0f);
  EXPECT_EQ(cut.Left(HousePart::kLeft), 1.0f);
  EXPECT_EQ(cut.Left(HousePart::kRight), 1.0f);
  EXPECT_EQ(cut.Left(HousePart::kRoom), 1.0f);
  Wait(cut, In(room, 0.0f, 0.0f, 1.4f), In(room, 12.0f, 0.0f, 6.0f), 1.0f);
  EXPECT_EQ(cut.Left(HousePart::kFront), 1.0f);
  EXPECT_EQ(cut.Left(HousePart::kRight), 0.0f);
}

TEST(HouseCut, KeepsTheCeilingOverACameraInTheRoom) {
  const HouseRoom& room = Town().rooms().front();
  HouseCut cut;
  Wait(cut, In(room, 0.0f, 0.0f, 1.4f), In(room, 0.5f, 1.0f, 1.3f), 1.0f);
  EXPECT_EQ(cut.Left(HousePart::kCeiling), 1.0f);
  EXPECT_EQ(cut.Left(HousePart::kFront), 1.0f);
}

TEST(HouseCut, StartsAtTheDoorwayAndEndsPastTheSteps) {
  const HouseRoom& room = Town().rooms().front();
  const Vector3 eye = In(room, room.door, 12.0f, 6.0f);
  HouseCut cut;
  Wait(cut, In(room, room.door, room.half_z + 1.2f, 1.2f), eye, 0.5f);
  EXPECT_EQ(cut.inside(), -1);
  EXPECT_EQ(cut.room(), -1);
  Wait(cut, In(room, room.door, room.half_z + 0.1f, 1.4f), eye, 0.5f);
  EXPECT_EQ(cut.inside(), 0);
  Wait(cut, In(room, room.door, room.half_z + 0.7f, 1.3f), eye, 0.5f);
  EXPECT_EQ(cut.inside(), 0);
  Wait(cut, In(room, room.door, room.half_z + 1.2f, 1.2f), eye, 0.1f);
  EXPECT_EQ(cut.inside(), -1);
  EXPECT_EQ(cut.room(), 0);
  EXPECT_GT(cut.Left(HousePart::kShell), 0.0f);
  EXPECT_LT(cut.Left(HousePart::kShell), 1.0f);
  Wait(cut, In(room, room.door, room.half_z + 1.2f, 1.2f), eye, 0.5f);
  EXPECT_EQ(cut.room(), -1);
}

TEST(HouseCut, LeavesTheHouseWholeForAPlayerOnTheRoof) {
  const HouseRoom& room = Town().rooms().front();
  HouseCut cut;
  Wait(cut, In(room, 0.0f, 0.0f, room.top + 1.4f), In(room, 0.0f, 9.0f, 14.0f),
       0.5f);
  EXPECT_EQ(cut.inside(), -1);
}
