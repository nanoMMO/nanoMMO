#include "client/render/renderer.h"

#include <memory>

#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/offscreen.h"
#include "client/render/tally.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

TEST(Renderer, ClearsToTheBackgroundColor) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Renderer renderer;
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});

  target.Render(renderer);

  const nanommo::Pixel expected{30, 144, 255, 255};
  EXPECT_EQ(target.ReadPixel(0, 0), expected);
  EXPECT_EQ(target.ReadPixel(63, 63), expected);
}

TEST(Renderer, DrawsACubeInTheMiddle) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Renderer renderer;
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
  renderer.set_cubes({{.color = Color{255, 0, 0, 255}}});

  target.Render(renderer);

  const nanommo::Pixel middle = target.ReadPixel(32, 32);
  EXPECT_GT(middle.r, 100);
  EXPECT_EQ(middle.g, 0);
  EXPECT_EQ(middle.b, 0);
  EXPECT_EQ(target.ReadPixel(0, 0), (nanommo::Pixel{30, 144, 255, 255}));
}

TEST(Renderer, DrawsTheTerrainBelowTheSky) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Content content;
  content.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::Renderer renderer(content);
  renderer.set_terrain(nanommo::Terrain(1, nanommo::PlainShape(content.world)),
                       0);
  renderer.set_background({30 / 255.0f, 144 / 255.0f, 255 / 255.0f});
  renderer.set_camera({.position = {0.0f, 10.0f, 0.0f},
                       .target = {0.0f, 10.0f, 100.0f},
                       .up = {0.0f, 1.0f, 0.0f},
                       .fovy = 50.0f,
                       .projection = CAMERA_PERSPECTIVE});

  target.Render(renderer);

  const nanommo::Pixel sky = target.ReadPixel(32, 2);
  EXPECT_GT(sky.b, sky.r + 100);
  EXPECT_NE(sky, (nanommo::Pixel{30, 144, 255, 255}));
  EXPECT_NE(target.ReadPixel(32, 48), sky);
  EXPECT_GT(renderer.work().draws, 1);
  EXPECT_LT(renderer.work().draws, 96);
}

TEST(Renderer, HasThoseWhoComeInFormOnceTheLoadingScreenLifts) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Content content;
  content.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::Renderer renderer(content);
  renderer.set_terrain(nanommo::Terrain(1, nanommo::PlainShape(content.world)),
                       0);
  renderer.set_arrivals(true);
  nanommo::Figure you;
  you.id = 1;
  you.you = true;
  nanommo::Figure neighbor;
  neighbor.id = 2;
  nanommo::Figure late;
  late.id = 3;
  nanommo::Figure far_off;
  far_off.id = 4;
  far_off.position = {80.0f, 0.0f, 0.0f};
  Camera3D camera = nanommo::GameCamera();
  camera.target = {0.0f, 0.0f, 0.0f};
  renderer.set_camera(camera);

  renderer.set_clear(0.0f);
  for (int frame = 0; frame < 5; ++frame) {
    renderer.set_figures({you, neighbor});
    renderer.Animate(0.5f);
  }
  EXPECT_EQ(renderer.figures()[0].dissolve, 1.0f);
  EXPECT_EQ(renderer.figures()[1].dissolve, 0.0f);

  renderer.set_clear(1.0f);
  float before = 1.0f;
  for (int frame = 0; frame < 40; ++frame) {
    renderer.set_figures({you, neighbor, late, far_off});
    renderer.Animate(0.05f);
    EXPECT_LE(renderer.figures()[0].dissolve, before);
    before = renderer.figures()[0].dissolve;
    if (frame == 0) {
      EXPECT_EQ(renderer.figures()[2].dissolve, 1.0f);
      EXPECT_EQ(renderer.figures()[3].dissolve, 0.0f);
    }
  }
  EXPECT_EQ(renderer.figures()[0].dissolve, 0.0f);
  EXPECT_EQ(renderer.figures()[2].dissolve, 0.0f);

  you.dissolve = 1.0f;
  renderer.set_figures({you});
  you.dissolve = 0.0f;
  renderer.set_figures({you});
  EXPECT_EQ(renderer.figures()[0].dissolve, 1.0f);
}

TEST(Renderer, RendersAPreviewIntoATexture) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(64, 64);
  nanommo::Renderer renderer;
  const Camera3D camera{
      .position = {0.0f, 0.9f, 4.0f},
      .target = {0.0f, 0.9f, 0.0f},
      .up = {0.0f, 1.0f, 0.0f},
      .fovy = 35.0f,
      .projection = CAMERA_PERSPECTIVE,
  };

  target.RenderPreview(renderer, nanommo::Figure{}, camera);

  EXPECT_NE(target.ReadPixel(32, 32), target.ReadPixel(0, 0));
}

namespace {

class Wired : public testing::Test {
 protected:
  static constexpr int kSide = 96;

  Wired()
      : window_(nanommo::Window::Create("test", kSide, kSide,
                                        nanommo::Window::Visibility::kHidden)),
        target_(kSide, kSide) {
    content_.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
    renderer_ = std::make_unique<nanommo::Renderer>(content_);
    renderer_->set_terrain(
        nanommo::Terrain(1, nanommo::PlainShape(content_.world)), 0);
    renderer_->set_camera({.position = {0.0f, 6.0f, 0.0f},
                           .target = {0.0f, 0.0f, 9.0f},
                           .up = {0.0f, 1.0f, 0.0f},
                           .fovy = 50.0f,
                           .projection = CAMERA_PERSPECTIVE});
  }

  // How much of the picture's lower half is close to black.
  float Dark() {
    nanommo::ResetTally();
    target_.Render(*renderer_);
    int dark = 0;
    for (int y = kSide / 2; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        const nanommo::Pixel pixel = target_.ReadPixel(x, y);
        dark += pixel.r + pixel.g + pixel.b < 90 ? 1 : 0;
      }
    }
    return static_cast<float>(dark) / (kSide * kSide / 2);
  }

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
  nanommo::Offscreen target_;
  nanommo::Content content_;
  std::unique_ptr<nanommo::Renderer> renderer_;
};

TEST_F(Wired, TheGroundIsDarkBetweenItsWiresOnceTheWaveHasGoneBy) {
  const float picture = Dark();

  renderer_->wires().Turn(nanommo::WireLook::kAlone, {0.0f, 0.0f});
  renderer_->wires().Update(60.0f);
  const float alone = Dark();

  EXPECT_LT(picture, 0.2f);
  EXPECT_GT(alone, 0.6f);
  EXPECT_LT(alone, 1.0f);
}

TEST_F(Wired, TheWaveHasntReachedTheGroundAheadOfIt) {
  const float picture = Dark();

  renderer_->wires().Turn(nanommo::WireLook::kAlone, {0.0f, -300.0f});
  renderer_->wires().Update(0.1f);

  EXPECT_FLOAT_EQ(Dark(), picture);
}

TEST_F(Wired, ThePictureWithItsWiresKeepsTheGroundLit) {
  renderer_->wires().Turn(nanommo::WireLook::kOver, {0.0f, 0.0f});
  renderer_->wires().Update(60.0f);

  EXPECT_LT(Dark(), 0.2f);
}

TEST_F(Wired, APartThatIsTurnedOffIsntDrawn) {
  Dark();
  const nanommo::Tally whole = renderer_->work().world;

  renderer_->set_parts({.land = false, .grass = false});
  Dark();
  const nanommo::Tally without = renderer_->work().world;

  EXPECT_GT(whole.draws, 0);
  EXPECT_GT(whole.triangles, 0);
  EXPECT_LT(without.draws, whole.draws);
  EXPECT_LT(without.triangles, whole.triangles);
}

}  // namespace
