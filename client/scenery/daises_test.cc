#include "client/scenery/daises.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/scenery/shapes.h"
#include "common/content/world.h"
#include "common/terrain/dais.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

class DaisesTest : public testing::Test {
 protected:
  const nanommo::world::World world_ = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int battle_ = nanommo::BattleLandOf(world_);
  const nanommo::world::Land land_ = nanommo::LandOf(world_, battle_);
  const nanommo::Terrain terrain_{1 + land_.seed(),
                                  nanommo::ShapeOf(world_, battle_)};
  const std::vector<nanommo::CanyonPiece> pieces_ =
      nanommo::Daises(land_.canyons());

  float Top(float x, float z) const {
    float top = -100.0f;
    for (const nanommo::CanyonPiece& piece : pieces_) {
      top = std::max(top, nanommo::HighestOver(piece.faces, x, z, top));
    }
    return top;
  }
};

TEST_F(DaisesTest, AreOfTheGlassOfTheCanyonsAtEachStandard) {
  EXPECT_EQ(pieces_.size(), 4u * 17u);
  for (const nanommo::CanyonPiece& piece : pieces_) {
    for (const nanommo::Face& face : piece.faces) {
      ASSERT_EQ(face.color.a, nanommo::kGlass);
    }
  }
}

TEST_F(DaisesTest, AreDrawnWherePlayersWalk) {
  for (const nanommo::world::Canyons::Court& court : land_.canyons().courts()) {
    if (!court.has_dais()) {
      continue;
    }
    const nanommo::Dais dais = nanommo::DaisOf(court);
    constexpr float kHalfAStep = 0.11f;
    for (float out = 0.25f; out < dais.reach(); out += 0.7f) {
      for (const Vector2 way : {Vector2{1.0f, 0.0f}, Vector2{-1.0f, 0.0f},
                                Vector2{0.0f, 1.0f}, Vector2{0.0f, -1.0f}}) {
        const float x = dais.middle.x + out * way.x + 0.3f * way.y;
        const float z = dais.middle.z + out * way.y + 0.3f * way.x;
        const float floor =
            terrain_.Height({.x = x, .z = z, .storey = nanommo::Dais::kStorey});
        EXPECT_NEAR(Top(x, z), floor, kHalfAStep) << x << ", " << z;
      }
    }
  }
}
