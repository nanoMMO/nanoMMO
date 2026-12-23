#include "client/scenery/underwater.h"

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/scenery/atmosphere.h"
#include "common/content/content.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

constexpr nanommo::Liquid kWater = {.deep = {20, 60, 160, 255},
                                    .shallow = {80, 160, 200, 255},
                                    .height = 0.0f,
                                    .wavelength = 9.0f,
                                    .pace = 1.0f};

nanommo::Atmosphere Noon() {
  nanommo::Atmosphere air;
  air.sky = {0.6f, 0.7f, 0.8f};
  air.sunlight = {0.9f, 0.8f, 0.6f};
  air.inks.fill({0.5f, 0.5f, 0.5f});
  air.inks_by_day = air.inks;
  return air;
}

}  // namespace

TEST(Underwater, BeginsAtTheSurfaceOfTheRiver) {
  const nanommo::Terrain terrain(
      1 + nanommo::Lands()[0].seed,
      nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  EXPECT_EQ(nanommo::Submerged(terrain, kWater, {-53.0f, 0.2f, 20.0f}, 0.0f),
            0.0f);
  EXPECT_FLOAT_EQ(
      nanommo::Submerged(terrain, kWater, {-53.0f, -0.8f, 20.0f}, 0.0f), 0.8f);
}

TEST(Underwater, IsDarkerWithTheDepthAndTakesTheHueOfDusk) {
  const nanommo::Atmosphere noon = nanommo::Underwater(Noon(), kWater, 1.0f);
  const nanommo::Atmosphere deeper = nanommo::Underwater(Noon(), kWater, 3.0f);
  EXPECT_LT(deeper.sky[2], noon.sky[2]);
  EXPECT_LT(noon.fog_far, 40.0f);

  nanommo::Atmosphere air = Noon();
  air.inks.fill({0.6f, 0.4f, 0.5f});
  const nanommo::Atmosphere dusk = nanommo::Underwater(air, kWater, 1.0f);
  EXPECT_GT(dusk.sky[0] / dusk.sky[1], 1.2f * noon.sky[0] / noon.sky[1]);
}
