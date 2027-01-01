#include "client/render/glimpse.h"

#include <cmath>
#include <memory>
#include <optional>
#include <utility>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"

namespace {

constexpr Camera3D kAhead{.position = {0.0f, 0.0f, 10.0f},
                          .target = {0.0f, 0.0f, 0.0f},
                          .up = {0.0f, 1.0f, 0.0f},
                          .fovy = 10.0f,
                          .projection = CAMERA_ORTHOGRAPHIC};

Camera3D Turned(float degrees) {
  Camera3D camera = kAhead;
  camera.target = {10.0f * std::sin(degrees * DEG2RAD), 0.0f,
                   10.0f - 10.0f * std::cos(degrees * DEG2RAD)};
  return camera;
}

Camera3D Moved(float away) {
  Camera3D camera = kAhead;
  camera.position.x += away;
  camera.target.x += away;
  return camera;
}

class GlimpseTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    target_ = LoadRenderTexture(64, 64);
    glimpse_ = std::make_unique<nanommo::Glimpse>();
  }

  void TearDown() override {
    glimpse_.reset();
    UnloadRenderTexture(target_);
  }

  // Of a plate that covers a quarter of the picture.
  void Frame(bool hidden) {
    BeginTextureMode(target_);
    ClearBackground(BLACK);
    BeginMode3D(kAhead);
    if (hidden) {
      DrawCube({0.0f, 0.0f, 5.0f}, 10.0f, 10.0f, 1.0f, RED);
    }
    rlDrawRenderBatchActive();
    glimpse_->Begin(kAhead);
    DrawCube({0.0f, 0.0f, 0.0f}, 5.0f, 5.0f, 1.0f, WHITE);
    rlDrawRenderBatchActive();
    glimpse_->End();
    EndMode3D();
    EndTextureMode();
    // Waits for the GPU.
    UnloadImage(LoadImageFromTexture(target_.texture));
  }

  std::unique_ptr<nanommo::Window> window_;
  RenderTexture2D target_{};
  std::unique_ptr<nanommo::Glimpse> glimpse_;
};

TEST_F(GlimpseTest, HasTheShareOfTheFrameThatNothingHides) {
  EXPECT_EQ(glimpse_->Share(kAhead), std::nullopt);
  for (int i = 0; i < 6; ++i) {
    Frame(false);
  }
  ASSERT_TRUE(glimpse_->Share(kAhead).has_value());
  EXPECT_NEAR(glimpse_->Share(kAhead).value_or(0.0f), 0.25f, 0.02f);
  for (int i = 0; i < 6; ++i) {
    Frame(true);
  }
  EXPECT_EQ(glimpse_->Share(kAhead), 0.0f);
}

TEST_F(GlimpseTest, HasNoAnswerForAnotherView) {
  for (int i = 0; i < 6; ++i) {
    Frame(false);
  }
  EXPECT_TRUE(glimpse_->Share(Turned(3.0f)).has_value());
  EXPECT_FALSE(glimpse_->Share(Turned(9.0f)).has_value());
  EXPECT_TRUE(glimpse_->Share(Moved(1.0f)).has_value());
  EXPECT_FALSE(glimpse_->Share(Moved(2.0f)).has_value());
}

TEST(SeesAlike, ComparesTheLensToo) {
  Camera3D closer = kAhead;
  closer.fovy -= 5.0f;
  EXPECT_FALSE(nanommo::SeesAlike(kAhead, closer));
  closer.fovy = kAhead.fovy - 1.0f;
  EXPECT_TRUE(nanommo::SeesAlike(kAhead, closer));
  closer.projection = CAMERA_PERSPECTIVE;
  EXPECT_FALSE(nanommo::SeesAlike(kAhead, closer));
}

}  // namespace
