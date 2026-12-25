#include "client/scenery/canyon_fires.h"

#include <vector>

#include <raylib.h>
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
  const float floor = land.canyons().floor();
  for (const nanommo::CanyonPiece& bowl : nanommo::FireBowls(fires)) {
    for (const nanommo::Face& face : bowl.faces) {
      for (const Vector3& corner : {face.a, face.b, face.c}) {
        if (terrain.FromCanyons(corner.x, corner.z) < 0.0f) {
          EXPECT_GT(corner.y, floor + 2.2f);
        }
      }
    }
  }
  EXPECT_EQ(nanommo::FireFlames(fires, land.canyons().fires()).size(),
            fires.size());
}
