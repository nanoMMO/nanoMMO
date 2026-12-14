#include "client/spiders.h"

#include <gtest/gtest.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace nanommo {
namespace {

Vector3 CentreOf(const SpiderPart& part) {
  return {part.transform.m12, part.transform.m13, part.transform.m14};
}

// The thorax is the body's first part, and the abdomen its second.
TEST(Spiders, StandsOnTheGroundAtItsFigureFacingItsWay) {
  const Spiders spiders;
  Figure figure;
  figure.spider = true;
  figure.position = {10.0f, 3.0f, -4.0f};
  for (const float yaw : {0.0f, std::numbers::pi_v<float> / 2}) {
    figure.yaw = yaw;
    const std::vector<SpiderPart> parts = spiders.Parts(figure);
    ASSERT_GT(parts.size(), 2u);
    const Vector3 thorax = CentreOf(parts[0]);
    const Vector3 abdomen = CentreOf(parts[1]);
    // About 12 cm up when it was trained, and five times that in the game.
    EXPECT_NEAR(thorax.y - figure.position.y, 0.6f, 0.15f);
    EXPECT_NEAR(thorax.x, figure.position.x, 0.1f);
    EXPECT_NEAR(thorax.z, figure.position.z, 0.1f);
    // The abdomen trails behind it, against the way it faces.
    const Vector3 ahead = {std::sin(yaw), 0.0f, std::cos(yaw)};
    const float behind =
        (abdomen.x - thorax.x) * ahead.x + (abdomen.z - thorax.z) * ahead.z;
    EXPECT_NEAR(behind, -0.17f * Spiders::kScale, 0.1f);
    float lowest = thorax.y;
    float widest = 0.0f;
    for (const SpiderPart& part : parts) {
      const Vector3 at = CentreOf(part);
      lowest = std::min(lowest, at.y);
      widest = std::max(widest, std::hypot(at.x - figure.position.x,
                                           at.z - figure.position.z));
    }
    // The feet touch the ground, and reach out about 1.3 m.
    EXPECT_NEAR(lowest, figure.position.y, 0.08f);
    EXPECT_NEAR(widest, 1.3f, 0.2f);
  }
}

// A limb's cylinder runs from the ball at one end to the ball at the other,
// and isn't mirrored, which would turn its faces inside out.
TEST(Spiders, DrawsEachLimbBetweenItsEnds) {
  const Spiders spiders;
  Figure figure;
  figure.spider = true;
  figure.yaw = 0.7f;
  const std::vector<SpiderPart> parts = spiders.Parts(figure);
  int limbs = 0;
  for (std::size_t i = 0; i + 2 < parts.size(); ++i) {
    if (parts[i].ball) continue;
    ++limbs;
    const Matrix& m = parts[i].transform;
    const Vector3 from = Vector3Transform({0, 0, 0}, m);
    const Vector3 to = Vector3Transform({0, 1, 0}, m);
    EXPECT_LT(Vector3Distance(from, CentreOf(parts[i + 1])), 1e-4f);
    EXPECT_LT(Vector3Distance(to, CentreOf(parts[i + 2])), 1e-4f);
    EXPECT_GT(MatrixDeterminant(m), 0.0f);
  }
  // A femur and a tibia on each leg.
  EXPECT_EQ(limbs, 16);
}

}  // namespace
}  // namespace nanommo
