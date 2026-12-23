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
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Parting;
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

}  // namespace

TEST(Parting, ThinsLeavesBeforeThePlayerAndKeepsTrunksAndWallsSolid) {
  for (const float distance : {8.0f, 15.0f, 24.0f}) {
    const Camera3D camera = Following(distance);
    const Parting parting(camera);
    const Vector3 middle = Toward(camera, 0.7f);
    EXPECT_FLOAT_EQ(parting.Left(middle, Of::kLeaves), 0.45f);
    EXPECT_FLOAT_EQ(parting.Left(middle, Of::kWood), 1.0f);
    EXPECT_FLOAT_EQ(parting.Left(middle, Of::kBuilt), 1.0f);
    for (const Of what : {Of::kLeaves, Of::kWood, Of::kBuilt}) {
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
  for (const Of what : {Of::kLeaves, Of::kWood, Of::kBuilt}) {
    EXPECT_FLOAT_EQ(beside(0.25f, what), 0.0f);
    EXPECT_FLOAT_EQ(beside(8.0f, what), 1.0f);
  }
  EXPECT_FLOAT_EQ(beside(0.7f, Of::kLeaves), 0.0f);
  EXPECT_GT(beside(0.7f, Of::kWood), 0.2f);
  EXPECT_FLOAT_EQ(beside(0.7f, Of::kBuilt), 1.0f);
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
        for (const bool built : {false, true}) {
          const float left = built ? parting.Left(at, Of::kBuilt)
                                   : std::min(parting.Left(at, Of::kLeaves),
                                              parting.Left(at, Of::kWood));
          if (left < 1.0f) {
            ++giving;
            EXPECT_TRUE(parting.Reaches(box, built))
                << x << " " << y << " " << z;
          } else {
            spared += parting.Reaches(box, built) ? 0 : 1;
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
  const RenderTexture2D target = LoadRenderTexture(kSide, kSide);
  const Camera3D camera = Following(15.0f);
  const Parting parting(camera);
  int soft = 0;
  for (const Of what : {Of::kLeaves, Of::kWood, Of::kBuilt}) {
    parting.Shade(shader, what == Of::kBuilt);
    const Vector4 bark = {0.0f, 0.0f, 0.0f,
                          (what == Of::kWood ? 253.0f : 252.0f) / 255.0f};
    SetShaderValue(shader, GetShaderLocation(shader, "bark"), &bark,
                   SHADER_UNIFORM_VEC4);
    for (float share = -0.2f; share < 1.2f; share += 0.2f) {
      for (float aside = 0.0f; aside < 4.0f; aside += 0.45f) {
        const Vector3 at =
            Vector3Add(Toward(camera, share), {aside, 2.0f * aside, 0.0f});
        SetShaderValue(shader, GetShaderLocation(shader, "at"), &at,
                       SHADER_UNIFORM_VEC3);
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

TEST(Parting, KeepsATrunkWholeBeforeThePlayer) {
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
  const auto red = [&](bool follows) {
    renderer.set_camera(camera, follows);
    target.Render(renderer);
    const nanommo::Pixel pixel = target.ReadPixel(kSide / 2, kSide / 2);
    return pixel.r - pixel.g;
  };
  EXPECT_LT(red(false), 60);
  EXPECT_LT(red(true), 60);
}
