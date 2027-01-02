#include "client/render/parting.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/cube.h"
#include "client/render/glsl.h"
#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "client/render/uniforms.h"
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Parting;
using nanommo::Trunk;
using nanommo::TrunkFades;
using Of = nanommo::Parting::Of;

Camera3D Following(float distance) {
  return {
      .position = {0.0f, 1.2f + 0.5f * distance, distance * std::sqrt(0.75f)},
      .target = {0.0f, 1.2f, 0.0f},
      .up = {0.0f, 1.0f, 0.0f},
      .fovy = 50.0f,
      .projection = CAMERA_PERSPECTIVE};
}

Vector3 Toward(const Camera3D& camera, float share) {
  return Vector3Lerp(camera.position, camera.target, share);
}

std::vector<Trunk> TrunkAt(float aside, float before) {
  return {{.foot = {aside, 0.0f, before}, .radius = 0.5f, .height = 7.0f}};
}

}  // namespace

TEST(Parting, ThinsLeavesAndFurnitureAndKeepsTrunksAndWallsSolid) {
  for (const float distance : {8.0f, 15.0f, 24.0f}) {
    const Camera3D camera = Following(distance);
    const Parting parting(camera);
    const Vector3 middle = Toward(camera, 0.7f);
    EXPECT_FLOAT_EQ(parting.Left(middle, Of::kLeaves), 0.45f);
    EXPECT_FLOAT_EQ(parting.Left(middle, Of::kWood), 1.0f);
    EXPECT_FLOAT_EQ(parting.Left(middle, Of::kBuilt), 1.0f);
    EXPECT_FLOAT_EQ(parting.Left(middle, Of::kFurniture), 0.3f);
    EXPECT_FLOAT_EQ(parting.Left(middle, Of::kSigns), 0.0f);
    for (const Of what :
         {Of::kLeaves, Of::kWood, Of::kBuilt, Of::kFurniture, Of::kSigns}) {
      EXPECT_FLOAT_EQ(
          parting.Left(Vector3Add(middle, {9.0f, 0.0f, 0.0f}), what), 1.0f);
      EXPECT_FLOAT_EQ(parting.Left(Toward(camera, 1.0f), what), 1.0f);
      EXPECT_FLOAT_EQ(parting.Left(Toward(camera, 1.3f), what), 1.0f);
    }
  }
}

TEST(Parting, HasASoftEdgeThatWidensTowardThePlayer) {
  const Camera3D camera = Following(15.0f);
  const Parting parting(camera);
  const auto wide = [&](float share, float left) {
    float aside = 0.0f;
    while (parting.Left(Vector3Add(Toward(camera, share), {aside, 0.0f, 0.0f}),
                        Of::kLeaves) < left) {
      aside += 0.01f;
    }
    return aside;
  };
  EXPECT_GT(wide(0.8f, 0.99f), wide(0.8f, 0.46f) + 0.5f);
  EXPECT_NEAR(wide(0.4f, 0.7f), 0.5f * wide(0.8f, 0.7f), 0.03f);
}

TEST(Parting, ClearsTheLensOfLeavesFurtherOffThanOfTrunksAndWalls) {
  const Camera3D camera = Following(8.0f);
  const Parting parting(camera);
  const auto beside = [&](float meters, Of what) {
    return parting.Left(Vector3Add(camera.position, {meters, 0.0f, 0.0f}),
                        what);
  };
  for (const Of what :
       {Of::kLeaves, Of::kWood, Of::kBuilt, Of::kFurniture, Of::kSigns}) {
    EXPECT_FLOAT_EQ(beside(0.25f, what), 0.0f);
    EXPECT_FLOAT_EQ(beside(8.0f, what), 1.0f);
  }
  EXPECT_FLOAT_EQ(beside(0.7f, Of::kLeaves), 0.0f);
  EXPECT_GT(beside(0.7f, Of::kWood), 0.2f);
  EXPECT_FLOAT_EQ(beside(0.7f, Of::kBuilt), 1.0f);
  EXPECT_FLOAT_EQ(beside(1.1f, Of::kSigns), 0.0f);
  EXPECT_LT(beside(2.0f, Of::kSigns), 0.5f);
}

TEST(Parting, ReachesAllThatGivesWay) {
  const Camera3D camera = Following(20.0f);
  const Parting parting(camera);
  int giving = 0;
  int spared = 0;
  for (float x = -20.0f; x <= 20.0f; x += 0.9f) {
    for (float y = -8.0f; y <= 24.0f; y += 0.9f) {
      for (float z = -10.0f; z <= 30.0f; z += 0.9f) {
        const Vector3 at = {x, y, z};
        const BoundingBox box = {Vector3SubtractValue(at, 0.05f),
                                 Vector3AddValue(at, 0.05f)};
        for (const Of what :
             {Of::kLeaves, Of::kBuilt, Of::kFurniture, Of::kSigns}) {
          const float left = what == Of::kLeaves
                                 ? std::min(parting.Left(at, Of::kLeaves),
                                            parting.Left(at, Of::kWood))
                                 : parting.Left(at, what);
          if (left < 1.0f) {
            ++giving;
            EXPECT_TRUE(parting.Reaches(box, what))
                << x << " " << y << " " << z;
          } else {
            spared += parting.Reaches(box, what) ? 0 : 1;
          }
        }
      }
    }
  }
  EXPECT_GT(giving, 1000);
  EXPECT_GT(spared, 10 * giving);
}

TEST(Parting, IsDrawnAsItIsWorkedOut) {
  constexpr int kSide = 32;
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", kSide, kSide,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  const std::string left = nanommo::WithIncludes(R"(#version 330
uniform vec3 at;
uniform vec4 bark;
out vec4 finalColor;
#include "parting.glsl"
void main() {
  float left = Left(at, bark);
  finalColor = vec4(left, Parted(left) ? 0.0 : 1.0, 0.0, 1.0);
}
)");
  const Shader shader = nanommo::LoadGlsl(nullptr, left.c_str());
  ASSERT_GE(GetShaderLocation(shader, "at"), 0);
  const nanommo::Uniforms uniforms(shader);
  const RenderTexture2D target = LoadRenderTexture(kSide, kSide);
  const Camera3D camera = Following(15.0f);
  const Parting parting(camera);
  int soft = 0;
  for (const Of what :
       {Of::kLeaves, Of::kWood, Of::kBuilt, Of::kFurniture, Of::kSigns}) {
    parting.Shade(uniforms, what);
    uniforms.Set("bark",
                 Vector4{0.0f, 0.0f, 0.0f,
                         (what == Of::kWood ? 253.0f : 252.0f) / 255.0f});
    for (float share = -0.2f; share < 1.2f; share += 0.2f) {
      for (float aside = 0.0f; aside < 4.0f; aside += 0.45f) {
        const Vector3 at =
            Vector3Add(Toward(camera, share), {aside, 2.0f * aside, 0.0f});
        uniforms.Set("at", at);
        BeginTextureMode(target);
        BeginShaderMode(shader);
        DrawRectangle(0, 0, kSide, kSide, WHITE);
        EndShaderMode();
        EndTextureMode();
        Image image = LoadImageFromTexture(target.texture);
        const Color middle = GetImageColor(image, kSide / 2, kSide / 2);
        int dots = 0;
        for (int y = 0; y < kSide; ++y) {
          for (int x = 0; x < kSide; ++x) {
            dots += GetImageColor(image, x, y).g > 127 ? 1 : 0;
          }
        }
        UnloadImage(image);
        const float expected = parting.Left(at, what);
        EXPECT_NEAR(static_cast<float>(middle.r) / 255.0f, expected, 0.02f)
            << share << ", " << aside;
        EXPECT_NEAR(static_cast<float>(dots) / (kSide * kSide), expected, 0.03f)
            << share << ", " << aside;
        soft += expected > 0.05f && expected < 0.95f ? 1 : 0;
      }
    }
  }
  EXPECT_GT(soft, 20);
  UnloadRenderTexture(target);
  UnloadShader(shader);
}

TEST(TrunkFades, FadesATrunkBeforeThePlayerAndLeavesTheOthers) {
  const Camera3D camera = Following(10.0f);
  const std::vector<Trunk> trunks = {
      {.foot = {0.0f, 0.0f, 4.0f}, .radius = 0.5f, .height = 7.0f},
      {.foot = {0.8f, 0.0f, 4.0f}, .radius = 0.5f, .height = 7.0f},
      {.foot = {0.0f, 0.0f, 1.0f}, .radius = 0.15f, .height = 7.0f},
      {.foot = {0.0f, 0.0f, -1.5f}, .radius = 0.5f, .height = 7.0f},
      {.foot = {0.0f, 0.0f, 11.0f}, .radius = 0.5f, .height = 7.0f},
      {.foot = {0.0f, 0.0f, 5.0f}, .radius = 0.5f, .height = 1.5f}};
  TrunkFades fades;
  fades.Update(camera, trunks, 1.0f);
  EXPECT_FLOAT_EQ(fades.Left(0), TrunkFades::kLeft);
  EXPECT_EQ(fades.fading(), std::vector<int>{0});
  for (const int solid : {-1, 1, 2, 3, 4, 5}) {
    EXPECT_FLOAT_EQ(fades.Left(solid), 1.0f) << solid;
  }
}

TEST(TrunkFades, WaitsLongerForAPlayerWhoRunsAndTakesAQuarterBothWays) {
  constexpr float kStep = 0.01f;
  TrunkFades fades;
  const auto steps = [&](float speed, float aside, float until) {
    int count = 0;
    float left = fades.Left(0);
    while (std::abs(fades.Left(0) - until) > 1e-4f && count < 200) {
      const float ran = speed * kStep * static_cast<float>(count);
      Camera3D camera = Following(10.0f);
      camera.position.x += ran;
      camera.target.x += ran;
      fades.Update(camera, TrunkAt(ran + aside, 4.0f), kStep);
      EXPECT_LT(std::abs(fades.Left(0) - left), 0.06f);
      left = fades.Left(0);
      ++count;
    }
    return static_cast<float>(count) * kStep;
  };
  for (const float speed : {0.0f, 6.0f}) {
    const float waits =
        speed > 0.0f ? TrunkFades::kWaits : TrunkFades::kWaitsAtRest;
    EXPECT_NEAR(steps(speed, 0.0f, TrunkFades::kLeft), waits + 0.25f, 0.03f);
    EXPECT_NEAR(steps(speed, 3.0f, 1.0f), 0.25f, 0.02f);
    fades.Update(Following(10.0f), TrunkAt(3.0f, 4.0f), 2.0f * kStep);
    EXPECT_TRUE(fades.fading().empty());
  }
}

TEST(TrunkFades, KeepsATrunkSolidThatThePlayerRunsPastOrTurnsPast) {
  for (const bool runs : {true, false}) {
    Camera3D camera = Following(10.0f);
    TrunkFades fades;
    for (int pass = 0; pass < 5; ++pass) {
      for (int step = 0; step < 24; ++step) {
        camera.position.x += 0.04f;
        camera.target.x += runs ? 0.04f : 0.0f;
        const float middle =
            std::lerp(camera.target.x, camera.position.x, 0.46f);
        fades.Update(camera, TrunkAt(middle, 4.0f), 0.02f);
        EXPECT_FLOAT_EQ(fades.Left(0), 1.0f);
      }
      fades.Update(camera, TrunkAt(camera.target.x + 9.0f, 4.0f), 0.02f);
    }
  }
}

TEST(TrunkFades, KeepsAFadedTrunkAtTheLimitFaded) {
  const Camera3D camera = Following(10.0f);
  TrunkFades fades;
  fades.Update(camera, TrunkAt(0.6f, 4.0f), 1.0f);
  EXPECT_TRUE(fades.fading().empty());
  fades.Update(camera, TrunkAt(0.3f, 4.0f), 1.0f);
  fades.Update(camera, TrunkAt(0.6f, 4.0f), 1.0f);
  EXPECT_FLOAT_EQ(fades.Left(0), TrunkFades::kLeft);
  fades.Update(camera, TrunkAt(0.8f, 4.0f), 1.0f);
  EXPECT_TRUE(fades.fading().empty());
}

TEST(TrunkFades, FadesATrunkOverHalfOfThePlayerAtRestAlone) {
  constexpr float kStep = 0.02f;
  for (const float speed : {0.0f, 6.0f}) {
    TrunkFades fades;
    for (int step = 0; step < 100; ++step) {
      const float ran = speed * kStep * static_cast<float>(step);
      Camera3D camera = Following(10.0f);
      camera.position.x += ran;
      camera.target.x += ran;
      fades.Update(camera, TrunkAt(ran + 0.45f, 4.0f), kStep);
    }
    EXPECT_FLOAT_EQ(fades.Left(0), speed > 0.0f ? 1.0f : TrunkFades::kLeft);
  }
}

TEST(TrunkFades, KeepsATrunkSolidBesideAPlayerAtRest) {
  TrunkFades fades;
  for (int step = 0; step < 100; ++step) {
    fades.Update(Following(10.0f), TrunkAt(0.52f, 4.0f), 0.02f);
  }
  EXPECT_FLOAT_EQ(fades.Left(0), 1.0f);
}

TEST(TrunkFades, FadesTheMostCentralOfMany) {
  const Camera3D camera = Following(20.0f);
  std::vector<Trunk> trunks;
  for (int k = 0; k < 6; ++k) {
    const float nth = static_cast<float>(k);
    trunks.push_back({.foot = {0.05f * nth, 0.0f, 5.0f + nth},
                      .radius = 0.5f,
                      .height = 20.0f});
  }
  std::ranges::reverse(trunks);
  TrunkFades fades;
  fades.Update(camera, trunks, 1.0f);
  EXPECT_EQ(fades.fading(), (std::vector<int>{4, 5}));
}

TEST(TrunkFades, ShowsThePlayerThroughATrunk) {
  constexpr int kSide = 96;
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", kSide, kSide,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(kSide, kSide);
  nanommo::Content content;
  content.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(content.world, 0));
  nanommo::Renderer renderer(content);
  renderer.set_terrain(terrain, 0);
  renderer.set_shadows(false);
  const nanommo::Tree& tree = *std::ranges::max_element(
      terrain.trees(), {}, nanommo::Terrain::TrunkReach);
  const float trunk = nanommo::Terrain::TrunkReach(tree);
  Camera3D camera = Following(12.0f);
  const Vector3 player = {tree.x, terrain.Height(tree.x, tree.z) + 1.5f,
                          tree.z - trunk - 2.0f};
  camera.position = Vector3Add(player, {0.0f, 1.0f, 2.0f * trunk + 7.0f});
  camera.target = player;
  renderer.set_cubes({{.position = player,
                       .size = {0.8f, 0.8f, 0.8f},
                       .color = {255, 0, 255, 255},
                       .glow = 1.0f}});
  const auto shown = [&](bool follows, float seconds) {
    renderer.set_camera(camera, follows);
    renderer.Animate(seconds);
    target.Render(renderer);
    const nanommo::Pixel pixel = target.ReadPixel(kSide / 2, kSide / 2);
    return pixel.r - pixel.g;
  };
  EXPECT_LT(shown(false, 1.0f), 60);
  EXPECT_LT(shown(true, 0.45f), 60);
  const int some = shown(true, 0.12f);
  const int most = shown(true, 0.3f);
  EXPECT_GT(some, 60);
  EXPECT_GT(most, some);
  EXPECT_LT(shown(false, 0.1f), 60);
  camera.position = Vector3Add(player, {0.0f, 0.5f, 1.6f});
  const int bare = shown(false, 0.1f);
  EXPECT_GT(most, bare / 3);
  EXPECT_LT(most, bare);
}
