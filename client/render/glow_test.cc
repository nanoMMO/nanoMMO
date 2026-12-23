#include "client/render/glow.h"

#include <memory>
#include <utility>
#include <vector>

#include <raylib.h>
#include <rlgl.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/plan.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/lamplight.h"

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

Vector4 ColorAt(const nanommo::Plan& plan, float x, float z) {
  constexpr int kHalves = RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16;
  Image image = {.data = rlReadTexturePixels(plan.texture(0), plan.pixels(),
                                             plan.pixels(), kHalves),
                 .width = plan.pixels(),
                 .height = plan.pixels(),
                 .mipmaps = 1,
                 .format = kHalves};
  ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32);
  const Vector3 place = plan.place();
  const auto pixel = [&](float from, float middle) {
    return static_cast<int>(((from - middle) * place.z + 0.5f) *
                            static_cast<float>(plan.pixels()));
  };
  const Vector4 color = static_cast<const Vector4*>(
      image.data)[pixel(z, place.y) * plan.pixels() + pixel(x, place.x)];
  UnloadImage(image);
  return color;
}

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

TEST_F(GlowMapTest, StopsALightAtTheWallThatItSees) {
  nanommo::Sight sight;
  sight.fill(1.0f);
  for (const int way : {46, 47, 0, 1, 2}) {
    sight.at(way) = 0.4f;
  }
  glow_->set_sights({sight});
  nanommo::PointLight light = At(0.0f, 0.0f);
  light.sight = 1;
  glow_->Cast(kCamera, std::vector<nanommo::PointLight>{light});
  const float before = ColorAt(glow_->plan(), 1.2f, 0.0f).x;
  EXPECT_GT(before, 0.3f);
  EXPECT_NEAR(ColorAt(glow_->plan(), -1.2f, 0.0f).x, before, 0.15f);
  EXPECT_EQ(ColorAt(glow_->plan(), 3.5f, 0.0f).x, 0.0f);
  EXPECT_GT(ColorAt(glow_->plan(), -3.5f, 0.0f).x, 0.03f);
  EXPECT_GT(ColorAt(glow_->plan(), 0.0f, 3.5f).x, 0.03f);
}

TEST_F(GlowMapTest, TellsHowMuchTheLandIsPaintedWith) {
  nanommo::PointLight lantern = At(-8.0f, 0.0f);
  lantern.painted = true;
  glow_->Cast(kCamera,
              std::vector<nanommo::PointLight>{lantern, At(8.0f, 0.0f)});
  const Vector4 painted = ColorAt(glow_->plan(), -8.0f, 0.0f);
  EXPECT_GT(painted.x, 0.5f);
  EXPECT_NEAR(painted.w, painted.x, 0.01f);
  const Vector4 fire = ColorAt(glow_->plan(), 8.0f, 0.0f);
  EXPECT_GT(fire.x, 0.5f);
  EXPECT_EQ(fire.w, 0.0f);
}

TEST_F(GlowMapTest, TellsWhatIsForTheFiguresAlone) {
  nanommo::PointLight key = At(0.0f, 0.0f);
  key.figures_alone = true;
  glow_->Cast(kCamera, std::vector<nanommo::PointLight>{key});
  const Vector4 lit = ColorAt(glow_->plan(), 0.0f, 0.0f);
  EXPECT_GT(lit.x, 0.5f);
  EXPECT_NEAR(lit.w, 2.0f * lit.x, 0.02f);
}
