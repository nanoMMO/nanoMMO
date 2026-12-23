#include "client/figures/cloaks.h"

#include <algorithm>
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

nanommo::Cloth Banner() {
  nanommo::items::Cloak cloak;
  cloak.set_length(1.0f);
  cloak.set_width(0.7f);
  return nanommo::Cloth(cloak);
}

std::vector<Vector3> Hung(const nanommo::Torso& torso, Vector3 air,
                          float turn = 0.0f) {
  nanommo::Cloth cloth = Banner();
  for (int frame = 0; frame < 180; ++frame) {
    cloth.Update(torso, air, turn, kFrame);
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

TEST(Cloth, StreamsBehindAWearerWhoRunsAndComesToRest) {
  const nanommo::Torso torso = Standing({{{0, 1, 0}, {0, 1.48f, 0}, 0.155f}});
  nanommo::Cloth cloth = Banner();
  const auto after = [&](Vector3 air, int frames) {
    float fastest = 0.0f;
    for (int frame = 0; frame < frames; ++frame) {
      const std::vector<Vector3> before = cloth.points();
      cloth.Update(torso, air, 0.0f, kFrame);
      if (!before.empty()) {
        fastest = std::max(
            fastest, Vector3Distance(before.back(), cloth.points().back()));
      }
    }
    return std::pair(cloth.points().back(), fastest / kFrame);
  };
  const auto [still, idle] = after({}, 240);
  const auto [running, unused] = after({0, 0, -6}, 120);
  const auto [rested, settled] = after({}, 240);
  EXPECT_LT(running.z, still.z - 0.4f);
  EXPECT_GT(running.y, still.y + 0.2f);
  EXPECT_NEAR(Vector3Distance(rested, still), 0.0f, 0.06f);
  EXPECT_LT(idle, 1.0f);
}

TEST(Cloth, StreamsLevelInADashAtAnyFrameRate) {
  const nanommo::Torso torso = Standing({{{0, 1, 0}, {0, 1.48f, 0}, 0.155f}});
  for (const float frame : {1.0f / 120.0f, 1.0f / 60.0f, 1.0f / 25.0f}) {
    nanommo::Cloth cloth = Banner();
    cloth.Update(torso, {}, 0.0f, frame);
    float highest = 0.0f;
    for (float left = 0.22f; left > 0.0f; left -= frame) {
      cloth.Update(torso, {0, 0, -210.0f * left}, 0.0f, frame);
      highest = std::max(highest, cloth.points().back().y);
    }
    EXPECT_GT(highest, 1.0f) << frame;
    EXPECT_LT(highest, 1.5f) << frame;
  }
}

TEST(Cloth, SwingsAgainstATurn) {
  const nanommo::Torso torso = Standing({});
  const float still = Hung(torso, {}).back().x;
  const float turning = Hung(torso, {}, 3.0f).back().x;
  const float other = Hung(torso, {}, -3.0f).back().x;
  EXPECT_NEAR(turning - still, still - other, 0.03f);
  EXPECT_GT(std::abs(turning - still), 0.08f);
}

TEST(Cloth, KeepsItsLengthInAGale) {
  const std::vector<Vector3> points = Hung(Standing({}), {0, 0, -12});
  const int middle = nanommo::Cloth::kAcross / 2;
  float length = 0.0f;
  for (int row = nanommo::Cloth::kMantle; row < nanommo::Cloth::kDown; ++row) {
    length +=
        Vector3Distance(points[row * nanommo::Cloth::kAcross + middle],
                        points[(row - 1) * nanommo::Cloth::kAcross + middle]);
  }
  EXPECT_NEAR(length, 1.0f, 0.2f);
}

TEST(Cloth, StaysBehindAnArmThatSwings) {
  nanommo::Cloth cloth = Banner();
  for (int frame = 0; frame < 180; ++frame) {
    const float swing = std::sin(0.3f * static_cast<float>(frame));
    const nanommo::Limb arm{
        {0.2f, 1.36f, 0}, {0.24f, 1.15f, -0.3f * swing}, 0.08f};
    cloth.Update(Standing({arm}), {}, 0.0f, kFrame);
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
