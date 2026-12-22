#include "client/render/glow.h"

#include <memory>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/scenery/atmosphere.h"

namespace {

constexpr Camera3D kCamera{.position = {0.0f, 8.0f, 10.0f},
                           .target = {0.0f, 0.0f, 0.0f},
                           .up = {0.0f, 1.0f, 0.0f},
                           .fovy = 50.0f,
                           .projection = CAMERA_PERSPECTIVE};

class GlowMapTest : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 64, 64,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    glow_ = std::make_unique<nanommo::GlowMap>();
  }

  std::unique_ptr<nanommo::Window> window_;
  std::unique_ptr<nanommo::GlowMap> glow_;
};

nanommo::PointLight At(float x, float z) {
  return {.at = {x, 1.0f, z}, .color = {1.0f, 0.5f, 0.2f}, .reach = 5.0f};
}

}  // namespace

TEST_F(GlowMapTest, TakesTheLightsThatReachWhatsRoundTheCamera) {
  glow_->Cast(kCamera, std::vector<nanommo::PointLight>{
                           At(0.0f, 0.0f), At(60.0f, -20.0f), At(0.0f, 200.0f),
                           At(-300.0f, 0.0f)});
  EXPECT_EQ(glow_->lights(), 2);
  glow_->Cast(kCamera, {});
  EXPECT_EQ(glow_->lights(), 0);
}

TEST_F(GlowMapTest, TakesMoreLightsThanOneDrawHolds) {
  std::vector<nanommo::PointLight> many;
  for (int i = 0; i < 300; ++i) {
    many.push_back(At(static_cast<float>(i % 20) - 10.0f,
                      static_cast<float>(i / 20) - 10.0f));
  }
  glow_->Cast(kCamera, many);
  EXPECT_EQ(glow_->lights(), 300);
}
