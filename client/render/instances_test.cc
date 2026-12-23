#include "client/render/instances.h"

#include <array>
#include <memory>
#include <utility>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/glsl.h"

namespace {

constexpr int kPixels = 64;

constexpr char kVertex[] = R"(#version 330
in vec3 vertexPosition;
uniform mat4 mvp;
flat out vec4 look;

#include "instances.glsl"

void main() {
  look = InstanceTexel(0);
  gl_Position = mvp * vec4(PlaceAt(InstancePlace(), vertexPosition), 1.0);
}
)";

constexpr char kFragment[] = R"(#version 330
flat in vec4 look;
out vec4 finalColor;

void main() {
  finalColor = look;
}
)";

class InstancesTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", kPixels, kPixels,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    shader_ = nanommo::LoadGlsl(kVertex, kFragment);
    cube_ = GenMeshCube(1.0f, 1.0f, 1.0f);
    ball_ = GenMeshSphere(0.5f, 6, 8);
    instances_ = std::make_unique<nanommo::Instances>();
  }

  void TearDown() override {
    UnloadImage(picture_);
    instances_.reset();
    UnloadMesh(ball_);
    UnloadMesh(cube_);
    UnloadShader(shader_);
  }

  // The view is 8 m across, from the front.
  template <typename... Shown>
  nanommo::Instances::Drawn Draw(const Shown&... shown) {
    const RenderTexture2D target = LoadRenderTexture(kPixels, kPixels);
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode3D({.position = {0.0f, 0.0f, 10.0f},
                 .target = {0.0f, 0.0f, 0.0f},
                 .up = {0.0f, 1.0f, 0.0f},
                 .fovy = 8.0f,
                 .projection = CAMERA_ORTHOGRAPHIC});
    const nanommo::Instances::Drawn drawn = instances_->Draw(shader_, shown...);
    EndMode3D();
    EndTextureMode();
    picture_ = LoadImageFromTexture(target.texture);
    ImageFlipVertical(&picture_);
    UnloadRenderTexture(target);
    return drawn;
  }

  int At(float x, float y) const {
    const Color color =
        GetImageColor(picture_, static_cast<int>((x + 4.0f) * kPixels / 8.0f),
                      static_cast<int>((4.0f - y) * kPixels / 8.0f));
    return ColorToInt(color);
  }

  std::unique_ptr<nanommo::Window> window_;
  Shader shader_{};
  Mesh cube_{};
  Mesh ball_{};
  std::unique_ptr<nanommo::Instances> instances_;
  Image picture_{};
};

TEST_F(InstancesTest, DrawsAMeshInOneCallAtEachPlaceInItsColor) {
  instances_->Add(cube_, MatrixTranslate(-2.0f, 0.0f, 0.0f), {.color = RED});
  instances_->Add(ball_, MatrixTranslate(0.0f, 2.0f, 0.0f), {.color = GREEN});
  instances_->Add(cube_, MatrixTranslate(2.0f, 0.0f, 0.0f), {.color = BLUE});
  instances_->Send();

  const nanommo::Instances::Drawn drawn = Draw();

  EXPECT_EQ(drawn.calls, 2);
  EXPECT_EQ(drawn.triangles, 2 * cube_.triangleCount + ball_.triangleCount);
  EXPECT_EQ(At(-2.0f, 0.0f), ColorToInt(RED));
  EXPECT_EQ(At(2.0f, 0.0f), ColorToInt(BLUE));
  EXPECT_EQ(At(0.0f, 2.0f), ColorToInt(GREEN));
  EXPECT_EQ(At(0.0f, 0.0f), ColorToInt(BLACK));
}

TEST_F(InstancesTest, LeavesOutTheGroupsThatArentShown) {
  for (const float x : {-2.0f, 0.0f, 2.0f}) {
    instances_->Group();
    instances_->Add(cube_, MatrixTranslate(x, 0.0f, 0.0f), {});
  }
  instances_->Send();

  const nanommo::Instances::Drawn drawn =
      Draw([](int group) { return group != 1; });

  EXPECT_EQ(drawn.calls, 2);
  EXPECT_EQ(At(-2.0f, 0.0f), ColorToInt(WHITE));
  EXPECT_EQ(At(0.0f, 0.0f), ColorToInt(BLACK));
  EXPECT_EQ(At(2.0f, 0.0f), ColorToInt(WHITE));
}

TEST_F(InstancesTest, MovesTheCornersOfASkinWithTheirBones) {
  Mesh boned = cube_;
  boned.vaoId = 0;
  boned.vboId = nullptr;
  boned.boneIndices = static_cast<unsigned char*>(
      MemAlloc(4 * boned.vertexCount * sizeof(unsigned char)));
  boned.boneWeights =
      static_cast<float*>(MemAlloc(4 * boned.vertexCount * sizeof(float)));
  for (int i = 0; i < boned.vertexCount; ++i) {
    boned.boneIndices[4 * i] = 1;
    boned.boneIndices[4 * i + 1] = 2;
    boned.boneWeights[4 * i] = 0.5f;
    boned.boneWeights[4 * i + 1] = 0.5f;
  }
  UploadMesh(&boned, false);
  const std::array<Matrix, 3> bones = {MatrixIdentity(),
                                       MatrixTranslate(4.0f, 0.0f, 0.0f),
                                       MatrixTranslate(0.0f, 4.0f, 0.0f)};

  instances_->Add(boned, bones, MatrixTranslate(0.0f, -1.0f, 0.0f), {});
  instances_->Send();
  Draw();

  EXPECT_EQ(At(2.0f, 1.0f), ColorToInt(WHITE));
  EXPECT_EQ(At(0.0f, -1.0f), ColorToInt(BLACK));
  EXPECT_EQ(At(2.0f, -1.0f), ColorToInt(BLACK));
  boned.vertices = nullptr;
  boned.texcoords = nullptr;
  boned.normals = nullptr;
  boned.indices = nullptr;
  UnloadMesh(boned);
}

TEST_F(InstancesTest, HoldsMoreThanARowOfTheTexture) {
  constexpr int kMany = 500;
  for (int i = 0; i < kMany; ++i) {
    instances_->Add(cube_, MatrixTranslate(-3.0f, 0.0f, 0.0f), {.color = RED});
  }
  instances_->set_lowered(2.0f);
  instances_->Add(cube_, MatrixTranslate(3.0f, 0.0f, 0.0f), {.color = GREEN});
  instances_->Send();

  EXPECT_EQ(Draw().calls, 1);
  EXPECT_EQ(At(-3.0f, 0.0f), ColorToInt(RED));
  EXPECT_EQ(At(3.0f, 0.0f), ColorToInt(BLACK));
  EXPECT_EQ(At(3.0f, -2.0f), ColorToInt(GREEN));
}

}  // namespace
