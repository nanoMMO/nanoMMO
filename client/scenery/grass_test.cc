#include "client/scenery/grass.h"

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/graphics.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/tread.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {
constexpr int kAcross = 128;

int Painted(const std::vector<Color>& picture) {
  int painted = 0;
  for (const Color& color : picture) {
    painted += color.r + color.g + color.b > 0 ? 1 : 0;
  }
  return painted;
}

int Changed(const std::vector<Color>& a, const std::vector<Color>& b) {
  int changed = 0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    changed += ColorIsEqual(a[i], b[i]) ? 0 : 1;
  }
  return changed;
}

void Light(Shader shader) {
  constexpr Vector3 kWhite{1.0f, 1.0f, 1.0f};
  for (const char* name :
       {"sun", "sunlight", "ambient", "skyTint", "groundTint"}) {
    SetShaderValue(shader, GetShaderLocation(shader, name), &kWhite,
                   SHADER_UNIFORM_VEC3);
  }
  constexpr float kFar = 1000.0f;
  for (const char* name : {"fogFar", "hazeHeight"}) {
    SetShaderValue(shader, GetShaderLocation(shader, name), &kFar,
                   SHADER_UNIFORM_FLOAT);
  }
}

class GrassTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    terrain_ =
        std::make_unique<nanommo::Terrain>(1, nanommo::ShapeOf(world, 0));
    grass_ = std::make_unique<nanommo::Grass>(*terrain_, nanommo::LookOf(0),
                                              nanommo::BiomeOf(0).turf(),
                                              nanommo::LandOf(world, 0), 0);
  }

  std::vector<Color> Picture(nanommo::GrassDetail detail) {
    constexpr float kX = 58.0f;
    constexpr float kZ = 40.0f;
    const float ground = terrain_->Height(kX, kZ);
    const Camera3D camera{.position = {kX, ground + 5.0f, kZ + 8.0f},
                          .target = {kX, ground, kZ},
                          .up = {0.0f, 1.0f, 0.0f},
                          .fovy = 50.0f,
                          .projection = CAMERA_PERSPECTIVE};
    const nanommo::Atmosphere atmosphere = nanommo::LookOf(0).atmosphere;
    const RenderTexture2D target = LoadRenderTexture(kAcross, kAcross);
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode3D(camera);
    Light(grass_->shader());
    grass_->Draw(
        camera, MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()),
        atmosphere, {}, {}, detail);
    EndMode3D();
    EndTextureMode();
    Image image = LoadImageFromTexture(target.texture);
    Color* colors = LoadImageColors(image);
    std::vector<Color> picture(colors, colors + kAcross * kAcross);
    UnloadImageColors(colors);
    UnloadImage(image);
    UnloadRenderTexture(target);
    return picture;
  }

  void Blow(Vector2 wind, const std::vector<nanommo::Foot>& feet = {}) {
    for (int i = 0; i < 30; ++i) {
      grass_->Update(1.0f / 60.0f, wind, {58.0f, 40.0f}, feet);
    }
  }

  std::unique_ptr<nanommo::Window> window_;
  std::unique_ptr<nanommo::Terrain> terrain_;
  std::unique_ptr<nanommo::Grass> grass_;
};

}  // namespace

TEST_F(GrassTest, DrawsMoreAtEachSettingAndNoneWhenOff) {
  EXPECT_EQ(Painted(Picture(nanommo::GrassDetail::kOff)), 0);
  EXPECT_EQ(grass_->triangles(), 0);
  int before = 0;
  for (const nanommo::GrassDetail detail :
       {nanommo::GrassDetail::kLow, nanommo::GrassDetail::kMedium,
        nanommo::GrassDetail::kHigh}) {
    EXPECT_GT(Painted(Picture(detail)), kAcross * kAcross / 5);
    EXPECT_GT(grass_->triangles(), before);
    before = grass_->triangles();
  }
}

TEST_F(GrassTest, MovesInTheWind) {
  Blow({4.0f, 0.0f});
  const std::vector<Color> before = Picture(nanommo::GrassDetail::kHigh);
  EXPECT_EQ(Changed(before, Picture(nanommo::GrassDetail::kHigh)), 0);
  Blow({4.0f, 0.0f});
  EXPECT_GT(Changed(before, Picture(nanommo::GrassDetail::kHigh)),
            kAcross * kAcross / 10);
}

TEST_F(GrassTest, StandsStillInCalmAir) {
  Blow({0.0f, 0.0f});
  const std::vector<Color> before = Picture(nanommo::GrassDetail::kHigh);
  Blow({0.0f, 0.0f});
  EXPECT_LT(Changed(before, Picture(nanommo::GrassDetail::kHigh)),
            kAcross * kAcross / 100);
}

TEST_F(GrassTest, BendsUnderAFoot) {
  Blow({0.0f, 0.0f});
  const std::vector<Color> before = Picture(nanommo::GrassDetail::kHigh);
  Blow({0.0f, 0.0f}, {{.at = {58.0f, 40.0f}, .radius = 1.0f}});
  EXPECT_GT(Changed(before, Picture(nanommo::GrassDetail::kHigh)), 200);
}

TEST(GrassLeft, ThinsOutWithTheDistance) {
  for (const nanommo::GrassDetail detail :
       {nanommo::GrassDetail::kLow, nanommo::GrassDetail::kMedium,
        nanommo::GrassDetail::kHigh}) {
    float before = nanommo::GrassLeft(0.0f, detail);
    EXPECT_GT(before, 0.3f);
    for (float away = 1.0f; away < 100.0f; away += 1.0f) {
      const float left = nanommo::GrassLeft(away, detail);
      EXPECT_LE(left, before);
      before = left;
    }
    EXPECT_EQ(before, 0.0f);
  }
  EXPECT_EQ(nanommo::GrassLeft(1.0f, nanommo::GrassDetail::kOff), 0.0f);
}
