#include "client/render/login_scene.h"

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

constexpr float kWide = 16.0f / 9.0f;
constexpr float kTall = 9.0f / 19.5f;

const nanommo::Terrain& Meadows() {
  static const nanommo::Terrain terrain(
      nanommo::LoginScene::kSeed,
      nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT),
                       nanommo::LoginScene::kLand));
  return terrain;
}

Vector2 Seen(const Camera3D& camera, float aspect, Vector3 at) {
  const Matrix seen = MatrixMultiply(
      GetCameraMatrix(camera),
      MatrixPerspective(camera.fovy * DEG2RAD, aspect, 0.1, 1e3));
  const Quaternion q = QuaternionTransform({at.x, at.y, at.z, 1.0f}, seen);
  return {q.x / q.w, q.y / q.w};
}

}  // namespace

TEST(LoginStage, IsOnOpenGroundOutsideTheTown) {
  const nanommo::Terrain& terrain = Meadows();
  const nanommo::LoginStage stage = nanommo::LoginStageOf(terrain);
  EXPECT_FALSE(terrain.InTown(stage.at.x, stage.at.z));
  for (const float across : {-3.0f, 0.0f, 3.0f}) {
    const Vector3 spot = stage.Spot(terrain, across, 0.0f);
    EXPECT_TRUE(terrain.Walkable(spot.x, spot.z)) << across;
  }
}

TEST(LoginStage, HasItsCameraOverTheGroundOnTheWayToTheCharacters) {
  const nanommo::Terrain& terrain = Meadows();
  const nanommo::LoginStage stage = nanommo::LoginStageOf(terrain);
  for (const float aspect : {kWide, kTall}) {
    for (float close = 0.0f; close <= 1.0f; close += 0.125f) {
      const Vector3 at = stage.CameraAt(close, aspect).position;
      EXPECT_GT(at.y, terrain.Height(at.x, at.z) + 0.8f) << close;
      EXPECT_TRUE(terrain.Walkable(at.x, at.z)) << close;
    }
  }
}

TEST(LoginStage, LeavesTheSideOfTheColumnToTheColumn) {
  const nanommo::LoginStage stage = nanommo::LoginStageOf(Meadows());
  const Vector3 chest = Vector3Add(stage.at, {0.0f, 1.2f, 0.0f});
  const Vector2 wide = Seen(stage.CameraAt(1.0f, kWide), kWide, chest);
  EXPECT_GT(wide.x, 0.1f);
  EXPECT_LT(wide.x, 0.7f);
  const Vector2 tall = Seen(stage.CameraAt(1.0f, kTall), kTall, chest);
  EXPECT_NEAR(tall.x, 0.0f, 0.1f);
  EXPECT_GT(tall.y, 0.0f);
}
