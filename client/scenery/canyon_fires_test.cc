#include "client/scenery/canyon_fires.h"

#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/render/triangles.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

TEST(CanyonFires, HangOverTheHeadsAlongEachWay) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int battle = nanommo::BattleLandOf(world);
  const nanommo::world::Land land = nanommo::LandOf(world, battle);
  const nanommo::Terrain terrain(1 + land.seed(),
                                 nanommo::ShapeOf(world, battle));
  const std::vector<nanommo::Frame> fires =
      nanommo::FiresOf(terrain, land.canyons());
  EXPECT_GT(fires.size(), 25u);
  EXPECT_LT(fires.size(), 80u);
  for (const nanommo::Frame& fire : fires) {
    const float out = terrain.FromCanyons(fire.origin.x, fire.origin.z);
    EXPECT_LT(out, -0.8f);
    EXPECT_GT(out, -2.0f);
    const Vector3 ahead = fire.At(0.0f, 0.0f, 1.0f);
    EXPECT_LT(terrain.FromCanyons(ahead.x, ahead.z), out);
  }
  constexpr float kWall = 0.3f;
  const float floor = land.canyons().floor();
  for (const nanommo::CanyonPiece& bowl :
       nanommo::FireBowls(fires, nanommo::BowlMount::kWall)) {
    for (const nanommo::Face& face : bowl.faces) {
      for (const Vector3& corner : {face.a, face.b, face.c}) {
        if (terrain.FromCanyons(corner.x, corner.z) < -kWall) {
          EXPECT_GT(corner.y, floor + 2.2f);
        }
      }
    }
  }
  EXPECT_EQ(nanommo::FireFlames(fires, land.canyons().fires()).size(),
            fires.size());
}

TEST(CanyonFires, StandOnThePostsBesideTheStairsOfThePlatforms) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::world::Land land =
      nanommo::LandOf(world, nanommo::BattleLandOf(world));
  const std::vector<nanommo::Frame> fires =
      nanommo::PostFiresOf(land.canyons());
  EXPECT_EQ(fires.size(), 4u * 8u);
  for (const nanommo::CanyonPiece& bowl :
       nanommo::FireBowls(fires, nanommo::BowlMount::kPost)) {
    for (const nanommo::Face& face : bowl.faces) {
      for (const Vector3& corner : {face.a, face.b, face.c}) {
        EXPECT_LT(Vector2Distance({corner.x, corner.z}, {bowl.at.x, bowl.at.z}),
                  0.6f);
      }
    }
  }
}
