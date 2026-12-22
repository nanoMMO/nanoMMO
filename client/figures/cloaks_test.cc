#include "client/figures/cloaks.h"

#include <utility>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

namespace {

constexpr float kFrame = 1.0f / 60.0f;

nanommo::Torso Standing(std::vector<nanommo::Limb> limbs) {
  return {{0.16f, 1.42f, 0}, {-0.16f, 1.42f, 0}, {0, 1.48f, 0}, {0, 1, 0}, 0,
          std::move(limbs)};
}

std::vector<Vector3> Hung(const nanommo::Torso& torso, Vector3 wind) {
  nanommo::items::Cloak cloak;
  cloak.set_length(1.0f);
  cloak.set_width(0.7f);
  nanommo::Cloth cloth(cloak);
  for (int frame = 0; frame < 120; ++frame) {
    cloth.Update(torso, wind, kFrame);
  }
  return cloth.points();
}

float Apart(Vector3 point, const nanommo::Limb& limb) {
  const Vector3 along = limb.to - limb.from;
  const float share = Clamp(Vector3DotProduct(point - limb.from, along) /
                                Vector3DotProduct(along, along),
                            0.0f, 1.0f);
  return Vector3Distance(point, limb.from + along * share);
}

}  // namespace

TEST(Cloth, HangsToItsLengthInStillAir) {
  const std::vector<Vector3> points =
      Hung(Standing({{{0, 1, 0}, {0, 1.48f, 0}, 0.155f}}), {});
  EXPECT_NEAR(points.back().y, 0.48f, 0.06f);
  EXPECT_NEAR(points[points.size() - nanommo::Cloth::kAcross].y,
              points.back().y, 0.02f);
}

TEST(Cloth, StaysOutsideTheBodyInTheWind) {
  const nanommo::Limb trunk{{0, 1, 0}, {0, 1.48f, 0}, 0.155f};
  const std::vector<Vector3> points = Hung(Standing({trunk}), {0, 0, 3});
  for (size_t i = nanommo::Cloth::kMantle * nanommo::Cloth::kAcross;
       i < points.size(); ++i) {
    EXPECT_GE(Apart(points[i], trunk), trunk.radius - 0.001f) << i;
  }
}

TEST(Cloth, LiesOverTheBackOfAMount) {
  const nanommo::Limb back{{0, 0.65f, -0.8f}, {0, 0.65f, 0.4f}, 0.3f};
  const std::vector<Vector3> points = Hung(Standing({back}), {});
  const int middle = nanommo::Cloth::kAcross / 2;
  for (size_t i = nanommo::Cloth::kMantle * nanommo::Cloth::kAcross;
       i < points.size(); ++i) {
    EXPECT_GE(Apart(points[i], back), back.radius - 0.001f) << i;
  }
  EXPECT_GT(points[points.size() - nanommo::Cloth::kAcross + middle].y, 0.9f);
}
