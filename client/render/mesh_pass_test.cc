#include "client/render/mesh_pass.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/glsl.h"
#include "client/render/render_frame.h"

namespace nanommo {
namespace {

constexpr const char* kVertex = R"(#version 330
layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec2 vertexTexCoord;
layout(location = 2) in vec3 vertexNormal;
layout(location = 4) in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
out vec2 at;
out vec3 facing;
out vec4 extra;
void main() {
  at = vertexTexCoord;
  facing = mat3(matNormal) * vertexNormal + 0.1 * matModel[3].xyz;
  extra = vertexTangent;
  gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* kFragment = R"(#version 330
in vec2 at;
in vec3 facing;
in vec4 extra;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform float bright;
out vec4 pixel;
void main() {
  vec3 color = texture(texture0, at).rgb * colDiffuse.rgb;
  pixel = vec4(bright * color * (0.7 + 0.3 * facing) + extra.rgb, 1.0);
}
)";

constexpr int kSide = 64;

struct Standing {
  const Mesh* mesh;
  const Material* material;
  Vector3 at;
  float bright;
};

class MeshPassTest : public testing::Test {
 protected:
  void SetUp() override {
    auto window =
        Window::Create("test", kSide, kSide, Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = std::move(*window);
    shader_ = LoadGlsl(kVertex, kFragment);
    cube_ = GenMeshCube(1.0f, 1.0f, 1.0f);
    ball_ = GenMeshSphere(0.6f, 12, 12);
    GenMeshTangents(&ball_);
    const Image checks = GenImageChecked(8, 8, 2, 2, WHITE, DARKGREEN);
    checks_ = LoadTextureFromImage(checks);
    UnloadImage(checks);
    for (Material* material : {&plain_, &tinted_, &checked_}) {
      *material = LoadMaterialDefault();
      material->shader = shader_;
    }
    tinted_.maps[MATERIAL_MAP_DIFFUSE].color = ORANGE;
    checked_.maps[MATERIAL_MAP_DIFFUSE].texture = checks_;
  }

  void TearDown() override {
    for (const Material& material : {plain_, tinted_, checked_}) {
      MemFree(material.maps);
    }
    UnloadTexture(checks_);
    UnloadMesh(ball_);
    UnloadMesh(cube_);
    UnloadShader(shader_);
  }

  void SetBright(float bright) const {
    SetShaderValue(shader_, GetShaderLocation(shader_, "bright"), &bright,
                   SHADER_UNIFORM_FLOAT);
  }

  static std::vector<uint8_t> Picture(const std::function<void()>& draw) {
    const RenderTexture2D target = LoadRenderTexture(kSide, kSide);
    BeginTextureMode(target);
    ClearBackground(SKYBLUE);
    BeginMode3D({.position = {2.0f, 3.0f, 5.0f},
                 .target = {},
                 .up = {0.0f, 1.0f, 0.0f},
                 .fovy = 50.0f,
                 .projection = CAMERA_PERSPECTIVE});
    draw();
    EndMode3D();
    EndTextureMode();
    const Image image = LoadImageFromTexture(target.texture);
    const std::span<const uint8_t> bytes(
        static_cast<const uint8_t*>(image.data),
        std::size_t{4} * kSide * kSide);
    std::vector<uint8_t> picture(bytes.begin(), bytes.end());
    UnloadImage(image);
    UnloadRenderTexture(target);
    return picture;
  }

  std::unique_ptr<Window> window_;
  Shader shader_{};
  Mesh cube_{};
  Mesh ball_{};
  Texture2D checks_{};
  Material plain_{};
  Material tinted_{};
  Material checked_{};
};

TEST_F(MeshPassTest, DrawsAsRaylibDoes) {
  const std::array<Standing, 6> standing = {{
      {&cube_, &plain_, {-1.5f, 0.0f, 0.0f}, 1.0f},
      {&ball_, &plain_, {0.0f, 0.0f, 0.0f}, 1.0f},
      {&cube_, &tinted_, {1.5f, 0.0f, 0.0f}, 0.5f},
      {&cube_, &checked_, {0.0f, 1.0f, -1.0f}, 0.5f},
      {&ball_, &checked_, {-1.0f, -1.0f, 1.0f}, 1.0f},
      {&cube_, &plain_, {1.0f, -1.0f, 1.0f}, 1.0f},
  }};

  const std::vector<uint8_t> raylibs = Picture([&] {
    for (const Standing& one : standing) {
      SetBright(one.bright);
      ResetExtras();
      DrawMesh(*one.mesh, *one.material,
               MatrixTranslate(one.at.x, one.at.y, one.at.z));
    }
  });
  const std::vector<uint8_t> ours = Picture([&] {
    MeshPass pass;
    for (const Standing& one : standing) {
      SetBright(one.bright);
      pass.Place(MatrixTranslate(one.at.x, one.at.y, one.at.z));
      pass.Draw(*one.mesh, *one.material);
    }
    EXPECT_EQ(pass.work().draws, 6);
  });

  EXPECT_EQ(ours, raylibs);
  EXPECT_NE(ours, Picture([] {}));
}

TEST_F(MeshPassTest, DrawsTheRunsOfAMeshAlone) {
  const int half = ball_.triangleCount / 2;
  const std::array<MeshPass::Run, 2> halves = {
      {{0, half}, {half, ball_.triangleCount - half}}};
  const auto picture = [&](std::span<const MeshPass::Run> runs) {
    return Picture([&] {
      MeshPass pass;
      SetBright(1.0f);
      pass.Draw(ball_, tinted_, runs);
      int triangles = 0;
      for (const auto& [first, count] : runs) {
        triangles += count;
      }
      EXPECT_EQ(pass.work().triangles, triangles);
    });
  };

  const std::vector<uint8_t> nothing = picture({});
  const std::vector<uint8_t> upper = picture({halves.data(), 1});
  const std::vector<uint8_t> whole = picture(halves);

  EXPECT_NE(upper, nothing);
  EXPECT_NE(upper, whole);
  EXPECT_EQ(whole, Picture([&] {
              MeshPass pass;
              pass.Draw(ball_, tinted_);
            }));
}

}  // namespace
}  // namespace nanommo
