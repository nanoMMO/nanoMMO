#include "client/figures/cloaks.h"

#include <raymath.h>
#include "gtest/gtest.h"

TEST(Cloth, DrapesOutsideTheBody) {
  nanommo::items::Cloak cloak;
  cloak.set_length(1.0f);
  cloak.set_width(0.7f);
  nanommo::Cloth cloth(cloak);
  const nanommo::Limb trunk{{0, 1, 0}, {0, 1.48f, 0}, 0.13f};
  const nanommo::Torso torso{{0.16f, 1.42f, 0},
                             {-0.16f, 1.42f, 0},
                             {0, 1.48f, 0},
                             {0, 1, 0},
                             0,
                             {trunk}};
  for (int frame = 0; frame < 120; ++frame) {
    cloth.Update(torso, {0, 0, 3}, 1.0f / 60.0f);
  }
  const int middle = nanommo::Cloth::kAcross * 2 + nanommo::Cloth::kAcross / 2;
  EXPECT_LE(cloth.points()[middle].z, -0.12f);
  EXPECT_NEAR(cloth.points().back().y, 0.41f, 0.15f);
}
