#include "client/figures/cloaks.h"

#include <cmath>
#include <utility>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

namespace {

constexpr float kFrame = 1.0f / 60.0f;

nanommo::Torso Standing(std::vector<nanommo::Limb> limbs) {
  return {.left = {0.16f, 1.42f, 0},
          .right = {-0.16f, 1.42f, 0},
          .neck = {0, 1.48f, 0},
          .hips = {0, 1, 0},
          .limbs = std::move(limbs)};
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

TEST(Cloth, StaysBehindAnArmThatSwings) {
  nanommo::items::Cloak cloak;
  cloak.set_length(1.0f);
  cloak.set_width(0.7f);
  nanommo::Cloth cloth(cloak);
  for (int frame = 0; frame < 180; ++frame) {
    const float swing = std::sin(0.3f * static_cast<float>(frame));
    const nanommo::Limb arm{
        {0.2f, 1.36f, 0}, {0.24f, 1.15f, -0.3f * swing}, 0.08f};
    cloth.Update(Standing({arm}), {}, kFrame);
    for (int i = nanommo::Cloth::kMantle * nanommo::Cloth::kAcross;
         i < static_cast<int>(cloth.points().size()); ++i) {
      const Vector3 point = cloth.points()[i];
      const float share = Clamp((1.36f - point.y) / 0.21f, 0.0f, 1.0f);
      const Vector3 at = Vector3Lerp(arm.from, arm.to, share);
      if (std::hypot(point.x - at.x, point.y - at.y) < 0.05f) {
        EXPECT_LT(point.z, at.z) << i << " in frame " << frame;
      }
    }
  }
}

TEST(Cloth, LiesOverTheBackOfAMount) {
  const nanommo::Limb back{{0, 0.65f, -0.8f}, {0, 0.65f, 0.4f}, 0.3f};
  nanommo::Torso rider = Standing({});
  rider.mount = back;
  const std::vector<Vector3> points = Hung(rider, {});
  const int middle = nanommo::Cloth::kAcross / 2;
  for (size_t i = nanommo::Cloth::kMantle * nanommo::Cloth::kAcross;
       i < points.size(); ++i) {
    EXPECT_GE(Apart(points[i], back), back.radius - 0.001f) << i;
  }
  EXPECT_GT(points[points.size() - nanommo::Cloth::kAcross + middle].y, 0.9f);
}

TEST(Cloth, LiesUnderABladeOnTheBackInTheWind) {
  const nanommo::Limb trunk{{0, 1, 0}, {0, 1.48f, 0}, 0.155f};
  nanommo::Torso torso = Standing({trunk});
  const Vector3 grip{-0.2f, 1.55f, -0.24f};
  const Vector3 tip{0.35f, 0.75f, -0.24f};
  torso.slung[0] = {.from = grip, .to = tip, .wide = 0.05f, .thick = 0.01f};
  for (const float wind : {0.0f, -4.0f, 4.0f}) {
    const std::vector<Vector3> points = Hung(torso, {0, 0, wind});
    int under = 0;
    for (size_t i = nanommo::Cloth::kMantle * nanommo::Cloth::kAcross;
         i < points.size(); ++i) {
      const float share = Clamp((1.55f - points[i].y) / 0.8f, 0.0f, 1.0f);
      const Vector3 at = Vector3Lerp(grip, tip, share);
      if (std::abs(points[i].x - at.x) < 0.05f && points[i].y > tip.y) {
        ++under;
        EXPECT_GT(points[i].z, at.z) << i << " in a wind of " << wind;
      }
    }
    EXPECT_GT(under, 3);
  }
}
