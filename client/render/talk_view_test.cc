#include "client/render/talk_view.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <span>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/scenery/buildings.h"
#include "common/content/world.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Bulk;
using nanommo::FollowCamera;
using nanommo::TalkPlace;
using nanommo::TalkTurn;
using nanommo::WorldGround;

void Settle(FollowCamera& camera, Vector3 you, const WorldGround& ground,
            std::span<const Bulk> bulks = {}, float seconds = 4.0f) {
  constexpr float kStep = 1.0f / 60.0f;
  const int frames = static_cast<int>(seconds / kStep);
  for (int frame = 0; frame < frames; ++frame) {
    camera.Update(you, 0.0f, 0.0f, 0.0f, ground, bulks, kStep);
  }
}

Vector3 Beside(Vector3 you, float yaw, float away) {
  return {you.x + away * std::sin(yaw), you.y, you.z + away * std::cos(yaw)};
}

TEST(TalkView, LeavesACameraThatShowsBoth) {
  const nanommo::Terrain terrain;
  const WorldGround ground(terrain);
  FollowCamera camera;
  Settle(camera, {}, ground);
  for (const float side : {-PI / 2.0f, PI / 2.0f}) {
    EXPECT_FALSE(TurnToShowBoth(
        camera, {}, Beside({}, camera.yaw() + side, 2.5f), {.ground = ground}));
  }
}

TEST(TalkView, LooksPastThePlayerWhoStandsInFront) {
  const nanommo::Terrain terrain;
  const WorldGround ground(terrain);
  const TalkPlace place{.ground = ground};
  FollowCamera camera;
  Settle(camera, {}, ground);
  const Vector3 them = Beside({}, camera.yaw() + PI, 2.0f);
  ASSERT_FALSE(ShowsBoth(camera.camera(), {}, them, place));
  const std::optional<TalkTurn> turn = TurnToShowBoth(camera, {}, them, place);
  ASSERT_TRUE(turn);
  EXPECT_LE(std::abs(turn->radians), 30.0f * DEG2RAD);

  camera.TurnBy(turn->radians);
  Settle(camera, {}, ground, {}, 1.2f);
  EXPECT_EQ(camera.left_to_turn(), 0.0f);
  EXPECT_TRUE(ShowsBoth(camera.camera(), {}, them, place));
}

TEST(TalkView, ShowsBothWhereTheWalkOfThePlayerEnds) {
  const nanommo::Terrain terrain;
  const WorldGround ground(terrain);
  const TalkPlace place{.ground = ground};
  constexpr float kOpens = 3.0f;
  constexpr float kEnds = 2.0f;
  constexpr float kFrame = 1.0f / 60.0f;
  constexpr float kStride = 5.0f * kFrame;
  const Vector3 them{};
  const Vector3 end = Beside(them, 0.0f, kEnds);
  for (int k = 0; k < 24; ++k) {
    FollowCamera camera;
    camera.Face(static_cast<float>(k) * 15.0f * DEG2RAD);
    Settle(camera, Beside(them, 0.0f, kOpens), ground);
    const std::optional<TalkTurn> turn =
        TurnToShowBoth(camera, end, them, place);
    camera.TurnBy(turn ? turn->radians : 0.0f);
    for (float away = kOpens; away > kEnds; away -= kStride) {
      camera.Update(Beside(them, 0.0f, away), 0.0f, 0.0f, 0.0f, ground, {},
                    kFrame);
    }
    Settle(camera, end, ground, {}, 1.5f);
    EXPECT_TRUE(ShowsBoth(camera.camera(), end, them, place)) << k;
  }
}

TEST(TalkView, TurnsAtOnceForAPlayerWithLessMotion) {
  const nanommo::Terrain terrain;
  const WorldGround ground(terrain);
  FollowCamera camera;
  Settle(camera, {}, ground);
  const float yaw = camera.yaw();
  camera = Turned(camera, {}, 1.0f, {.ground = ground});
  EXPECT_NEAR(camera.yaw(), yaw + 1.0f, 1e-4f);
  const Vector3 from = camera.camera().position;
  Settle(camera, {}, ground, {}, 0.5f);
  EXPECT_LT(Vector3Distance(camera.camera().position, from), 0.05f);
}

TEST(TalkView, ShowsTheFaceOfWhoStandsBetweenTheCameraAndThePlayer) {
  const nanommo::Terrain terrain;
  const WorldGround ground(terrain);
  FollowCamera camera;
  Settle(camera, {}, ground);
  const Vector3 them = Beside({}, camera.yaw() + 0.6f, 2.0f);
  const std::optional<TalkTurn> turn =
      TurnToShowBoth(camera, {}, them, {.ground = ground});
  ASSERT_TRUE(turn);
  const Vector3 from = Vector3Subtract(turn->settled.camera().position, them);
  EXPECT_LT(Vector3Angle({from.x, 0.0f, from.z}, Vector3Negate(them)), 1.95f);
}

TEST(TalkView, LooksPastALampPost) {
  const nanommo::Terrain terrain;
  const WorldGround ground(terrain);
  FollowCamera camera;
  Settle(camera, {}, ground);
  const Vector3 them = Beside({}, camera.yaw() + PI / 2.0f, 2.5f);
  const Vector3 post = Vector3Lerp(camera.camera().position, them, 0.7f);
  const std::vector<BoundingBox> furniture = {
      {{post.x - 0.25f, 0.0f, post.z - 0.25f},
       {post.x + 0.25f, 4.0f, post.z + 0.25f}}};
  const std::optional<TalkTurn> turn = TurnToShowBoth(
      camera, {}, them, {.ground = ground, .furniture = furniture});
  ASSERT_TRUE(turn);
  EXPECT_LE(std::abs(turn->radians), 40.0f * DEG2RAD);
  EXPECT_FALSE(TurnToShowBoth(camera, {}, them,
                              {.ground = ground,
                               .furniture = std::vector<BoundingBox>{
                                   {them, Vector3Scale(them, 2.0f)}}}));
}

TEST(TalkView, LeavesTheCameraToAPlayerWhoTurnsIt) {
  const nanommo::Terrain terrain;
  FollowCamera camera;
  camera.TurnBy(1.0f);
  camera.Update({}, 0.0f, 0.0f, 0.0f, terrain, {}, 0.05f);
  EXPECT_GT(camera.left_to_turn(), 0.0f);
  camera.Update({}, 0.1f, 0.0f, 0.0f, terrain, {}, 0.05f);
  EXPECT_EQ(camera.left_to_turn(), 0.0f);
}

TEST(TalkView, ShowsBothAtTheStallsAndTheHousesOfTheTown) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  const WorldGround ground(terrain);
  std::vector<Bulk> bulks = nanommo::BulksOf(
      terrain,
      nanommo::PlaceBuildings(terrain, nanommo::LandOf(world, 0).town()));
  std::ranges::copy(nanommo::WallBulks(terrain), std::back_inserter(bulks));
  const TalkPlace place{.ground = ground, .bulks = bulks};
  int seen = 0;
  int shown = 0;
  int views = 0;
  for (const Vector2 stands :
       {Vector2{-12.5f, 1.0f}, Vector2{12.9f, 0.7f}, Vector2{19.6f, -3.4f}}) {
    const Vector3 them{stands.x, terrain.Height(stands.x, stands.y), stands.y};
    for (float from = 0.0f; from < 6.0f; from += 1.0f) {
      const Vector3 you = Beside(them, from, 2.0f);
      if (!terrain.Walkable(you.x, you.z)) {
        continue;
      }
      for (float yaw = 0.0f; yaw < 6.0f; yaw += 1.0f) {
        FollowCamera camera;
        camera.Face(yaw);
        Settle(camera, you, ground, bulks, 2.0f);
        ++views;
        const bool both = ShowsBoth(camera.camera(), you, them, place);
        seen += both ? 1 : 0;
        const auto turn = TurnToShowBoth(camera, you, them, place);
        shown += both || turn ? 1 : 0;
      }
    }
  }
  EXPECT_GT(views, 60);
  EXPECT_LT(seen, views * 3 / 4);
  EXPECT_GE(shown, views * 49 / 50);
}

}  // namespace
