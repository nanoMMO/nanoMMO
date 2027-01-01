#include "client/scenery/foliage.h"

#include <algorithm>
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
#include "client/render/uniforms.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/leafage.h"

namespace {

using nanommo::LeafDetail;

constexpr int kAcross = 128;
constexpr Color kGreen{70, 140, 60, 255};

nanommo::Leafage Ball() {
  return {
      .clumps = {{.reach = {2.0f, 1.5f, 2.0f}, .belly = 1.0f, .color = kGreen}},
      .leaf = 0.5f,
      .crown = {.middle = {0.0f, -0.5f, 0.0f}, .color = kGreen}};
}

nanommo::Leafage Fir() {
  return {.clumps = {{.middle = {0.0f, 2.0f, 0.0f},
                      .reach = {2.0f, 0.0f, 2.0f},
                      .belly = 2.5f,
                      .boughs = 9,
                      .color = kGreen}},
          .leaf = 0.8f,
          .crown = {.color = kGreen}};
}

struct Shown {
  std::vector<Color> pixels;
  int triangles = 0;

  int painted() const {
    return static_cast<int>(std::ranges::count_if(
        pixels,
        [](const Color& color) { return color.r + color.g + color.b > 0; }));
  }
  int changed(const Shown& other) const {
    int changed = 0;
    for (std::size_t k = 0; k < pixels.size(); ++k) {
      changed += ColorIsEqual(pixels[k], other.pixels[k]) ? 0 : 1;
    }
    return changed;
  }
};

class FoliageTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    Grow({Ball(), Fir()});
  }

  void Grow(const std::vector<nanommo::Leafage>& trees) {
    foliage_ = std::make_unique<nanommo::Foliage>(programs_, trees);
  }

  Shown Picture(LeafDetail detail, float away = 9.0f) {
    const Camera3D camera{.position = {0.0f, 1.0f, away},
                          .up = {0.0f, 1.0f, 0.0f},
                          .fovy = 50.0f,
                          .projection = CAMERA_PERSPECTIVE};
    const RenderTexture2D target = LoadRenderTexture(kAcross, kAcross);
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode3D(camera);
    const nanommo::Atmosphere atmosphere = nanommo::LookOf(0).atmosphere;
    const nanommo::Uniforms& shader = foliage_->program();
    for (const char* name : {"sun", "lightFrom", "styleLight", "styleShade"}) {
      shader.Set(name, Vector3{1.0f, 1.0f, 1.0f});
    }
    for (const char* name : {"fogFar", "hazeHeight"}) {
      shader.Set(name, 1000.0f);
    }
    foliage_->Draw(
        camera, MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()),
        atmosphere, nullptr, detail);
    EndMode3D();
    EndTextureMode();
    Image image = LoadImageFromTexture(target.texture);
    Color* colors = LoadImageColors(image);
    Shown shown{.pixels = {colors, colors + kAcross * kAcross},
                .triangles = foliage_->triangles()};
    UnloadImageColors(colors);
    UnloadImage(image);
    UnloadRenderTexture(target);
    return shown;
  }

  void Blow(Vector2 wind) {
    for (int k = 0; k < 40; ++k) {
      breeze_.Update(1.0f / 60.0f, wind);
    }
    foliage_->set_breeze(breeze_);
  }

  std::unique_ptr<nanommo::Window> window_;
  nanommo::ProgramPool programs_;
  std::unique_ptr<nanommo::Foliage> foliage_;
  nanommo::Breeze breeze_;
};

TEST_F(FoliageTest, CoversACrownAndATierOfAFir) {
  for (const nanommo::Leafage& tree : {Ball(), Fir()}) {
    Grow({tree});
    EXPECT_GT(Picture(LeafDetail::kHigh).painted(), kAcross * kAcross / 12);
  }
}

TEST_F(FoliageTest, DrawsMoreInHighDetailAndUpClose) {
  EXPECT_EQ(Picture(LeafDetail::kNone).triangles, 0);
  const int low = Picture(LeafDetail::kLow).triangles;
  const int high = Picture(LeafDetail::kHigh).triangles;
  EXPECT_GT(low, 0);
  EXPECT_GT(high, low);
  EXPECT_LT(Picture(LeafDetail::kHigh, 50.0f).triangles, high / 2);
  const float past = nanommo::LeavesReach(LeafDetail::kHigh) + 5.0f;
  EXPECT_EQ(Picture(LeafDetail::kHigh, past).triangles, 0);
}

TEST_F(FoliageTest, MovesInTheWindAndStandsStillInCalmAir) {
  const Shown before = Picture(LeafDetail::kHigh);
  Blow({0.0f, 0.0f});
  EXPECT_EQ(before.changed(Picture(LeafDetail::kHigh)), 0);
  Blow({6.0f, 0.0f});
  EXPECT_GT(before.changed(Picture(LeafDetail::kHigh)), 200);
}

TEST(LeavesLeft, ThinsOutWithTheDistance) {
  for (const LeafDetail detail : {LeafDetail::kLow, LeafDetail::kHigh}) {
    float before = nanommo::LeavesLeft(0.0f, detail);
    EXPECT_GT(before, 0.3f);
    for (float away = 1.0f; away < 150.0f; away += 1.0f) {
      const float left = nanommo::LeavesLeft(away, detail);
      EXPECT_LE(left, before);
      before = left;
    }
    EXPECT_EQ(before, 0.0f);
  }
}

}  // namespace
