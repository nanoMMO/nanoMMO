#include "client/render/shadows.h"

#include <array>
#include <cmath>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/render/camera.h"

TEST(ShadowSun, CastsFromTheSunWhileItsHigh) {
  const std::array<float, 3> sun = {0.0f, 2.0f, 2.0f};
  const std::array<float, 3> cast = nanommo::ShadowSun(sun);
  EXPECT_NEAR(cast[0], 0.0f, 1e-6f);
  EXPECT_NEAR(cast[1], std::sqrt(0.5f), 1e-6f);
  EXPECT_NEAR(cast[2], std::sqrt(0.5f), 1e-6f);
}

TEST(ShadowSun, LiftsALowSunAndKeepsItsWayAcrossTheGround) {
  const float low = 3.0f * 3.14159265f / 180.0f;
  const std::array<float, 3> sun = {std::cos(low) * 0.6f, std::sin(low),
                                    std::cos(low) * 0.8f};
  const std::array<float, 3> cast = nanommo::ShadowSun(sun);
  EXPECT_NEAR(std::asin(cast[1]), nanommo::kShadowSunLowest, 1e-5f);
  EXPECT_NEAR(std::hypot(std::hypot(cast[0], cast[1]), cast[2]), 1.0f, 1e-5f);
  EXPECT_NEAR(cast[0] / cast[2], 0.75f, 1e-5f);
  EXPECT_LT(std::hypot(cast[0], cast[2]) / cast[1], 2.0f);
}
TEST(ShadowSpan, HoldsTheGroundAtTheLowerEdgeOfTheScreen) {
  constexpr float kAspect = 1.87f;
  for (const float distance : {4.0f, 8.0f, 12.5f, 20.0f, 30.0f}) {
    for (const float pitch : {0.2f, 0.35f, 0.6f, 1.0f}) {
      Camera3D camera = nanommo::GameCamera();
      camera.target = {0.0f, 1.2f, 0.0f};
      camera.position = {0.0f, 1.2f + distance * std::sin(pitch),
                         distance * std::cos(pitch)};
      const nanommo::ShadowSpan span = nanommo::SpanOf(camera, kAspect);
      const float half = 0.5f * camera.fovy * DEG2RAD;
      const Vector3 ahead =
          Vector3Normalize(Vector3Subtract(camera.target, camera.position));
      const Vector3 right = {1.0f, 0.0f, 0.0f};
      const Vector3 up = Vector3CrossProduct(right, ahead);
      const Vector3 ray = Vector3Add(
          ahead, Vector3Add(Vector3Scale(up, -std::tan(half)),
                            Vector3Scale(right, std::tan(half) * kAspect)));
      const float far = -camera.position.y / ray.y;
      const Vector3 corner =
          Vector3Add(camera.position, Vector3Scale(ray, far));
      EXPECT_LE(std::hypot(corner.x, corner.z + span.ahead),
                nanommo::kShadowWhole * span.reach + 0.05f)
          << distance << " " << pitch;
      EXPECT_GE(span.ahead + span.reach, 20.0f) << distance << " " << pitch;
    }
  }
}
