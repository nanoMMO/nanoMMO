#include "client/render/shadows.h"

#include <array>
#include <cmath>

#include "gtest/gtest.h"

TEST(ShadowSun, CastsFromTheSunWhileItsHigh) {
  const std::array<float, 3> sun = {0.0f, 2.0f, 2.0f};
  const std::array<float, 3> cast = nanommo::ShadowSun(sun);
  EXPECT_NEAR(cast[0], 0.0f, 1e-6f);
  EXPECT_NEAR(cast[1], std::sqrt(0.5f), 1e-6f);
  EXPECT_NEAR(cast[2], std::sqrt(0.5f), 1e-6f);
}

TEST(ShadowSun, LiftsALowSunAndKeepsItsWayAcrossTheGround) {
  // Three degrees up, in the south-east, where a shadow would be nineteen
  // times what casts it.
  const float low = 3.0f * 3.14159265f / 180.0f;
  const std::array<float, 3> sun = {std::cos(low) * 0.6f, std::sin(low),
                                    std::cos(low) * 0.8f};
  const std::array<float, 3> cast = nanommo::ShadowSun(sun);
  EXPECT_NEAR(std::asin(cast[1]), nanommo::kShadowSunLowest, 1e-5f);
  EXPECT_NEAR(std::hypot(std::hypot(cast[0], cast[1]), cast[2]), 1.0f, 1e-5f);
  EXPECT_NEAR(cast[0] / cast[2], 0.75f, 1e-5f);
  // No more than about twice the height.
  EXPECT_LT(std::hypot(cast[0], cast[2]) / cast[1], 2.0f);
}
