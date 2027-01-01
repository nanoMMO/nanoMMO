#include "client/render/reflections.h"

#include <cstddef>
#include <memory>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/cube.h"
#include "client/render/renderer.h"
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

constexpr Camera3D kOutToSea{.position = {0.0f, 6.0f, -200.0f},
                             .target = {0.0f, 2.0f, -230.0f},
                             .up = {0.0f, 1.0f, 0.0f},
                             .fovy = 50.0f,
                             .projection = CAMERA_PERSPECTIVE};

Vector3 Seen(const Camera3D& camera, Vector3 at) {
  return Vector3Transform(at, GetCameraMatrix(camera));
}

std::vector<Color> Picture(const nanommo::Renderer& renderer) {
  const RenderTexture2D target = LoadRenderTexture(64, 64);
  BeginTextureMode(target);
  renderer.Draw();
  EndTextureMode();
  Image image = LoadImageFromTexture(target.texture);
  Color* colors = LoadImageColors(image);
  std::vector<Color> picture(colors, colors + 64 * 64);
  UnloadImageColors(colors);
  UnloadImage(image);
  UnloadRenderTexture(target);
  return picture;
}

bool Match(const std::vector<Color>& a, const std::vector<Color>& b) {
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (!ColorIsEqual(a[i], b[i])) {
      return false;
    }
  }
  return true;
}

TEST(Mirrored, SeesAPointWhereTheCameraSeesItsReflectionLeftToRight) {
  const Camera3D camera{.position = {3.0f, 7.0f, 12.0f},
                        .target = {-2.0f, 1.0f, 0.0f},
                        .up = {0.0f, 1.0f, 0.0f},
                        .fovy = 50.0f,
                        .projection = CAMERA_PERSPECTIVE};
  const Vector3 reflection =
      Seen(nanommo::Mirrored(camera, 1.0f), {4.0f, 6.0f, -9.0f});
  const Vector3 seen = Seen(camera, {4.0f, -4.0f, -9.0f});
  EXPECT_NEAR(reflection.x, -seen.x, 1e-4f);
  EXPECT_NEAR(reflection.y, seen.y, 1e-4f);
  EXPECT_NEAR(reflection.z, seen.z, 1e-4f);
}

TEST(CutBelow, KeepsWhatIsOverTheHeightWhereItWasOnScreen) {
  const Camera3D camera{.position = {3.0f, -7.0f, 12.0f},
                        .target = {-2.0f, 1.0f, 0.0f},
                        .up = {0.0f, -1.0f, 0.0f},
                        .fovy = 50.0f,
                        .projection = CAMERA_PERSPECTIVE};
  const Matrix view = GetCameraMatrix(camera);
  const Matrix whole = MatrixPerspective(50.0 * DEG2RAD, 1.5, 0.05, 4000.0);
  const Matrix cut = nanommo::CutBelow(whole, view, -0.5f);
  const auto clip = [&](const Matrix& projection, Vector3 at) {
    const Matrix all = MatrixMultiply(view, projection);
    return Vector4{all.m0 * at.x + all.m4 * at.y + all.m8 * at.z + all.m12,
                   all.m1 * at.x + all.m5 * at.y + all.m9 * at.z + all.m13,
                   all.m2 * at.x + all.m6 * at.y + all.m10 * at.z + all.m14,
                   all.m3 * at.x + all.m7 * at.y + all.m11 * at.z + all.m15};
  };

  for (const float away : {1.0f, 20.0f, 90.0f}) {
    const Vector3 over{-2.0f, -0.4f, -away};
    const Vector3 under{-2.0f, -0.6f, -away};
    EXPECT_GT(clip(cut, over).z, -clip(cut, over).w) << away;
    EXPECT_LT(clip(cut, over).z, clip(cut, over).w) << away;
    EXPECT_LT(clip(cut, under).z, -clip(cut, under).w) << away;
    EXPECT_GT(clip(whole, under).z, -clip(whole, under).w) << away;
    EXPECT_FLOAT_EQ(clip(cut, over).x, clip(whole, over).x);
    EXPECT_FLOAT_EQ(clip(cut, over).w, clip(whole, over).w);
  }
}

TEST(Reflections, AreLeftOutWhileSomethingHidesTheWater) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Content content;
  content.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::Renderer renderer(content);
  renderer.set_terrain(nanommo::Terrain(1, nanommo::PlainShape(content.world)),
                       0);
  renderer.set_camera(kOutToSea);
  const auto mirrored_after = [&](int frames) {
    for (int i = 0; i < frames; ++i) {
      Picture(renderer);
    }
    return renderer.work().reflected_draws > 0;
  };
  constexpr int kFrames = 6;
  const nanommo::Cube in_the_sea{.position = {0.0f, 1.5f, -222.0f},
                                 .size = {4.0f, 3.0f, 4.0f},
                                 .color = RED};
  const nanommo::Cube wall{.position = {0.0f, 5.0f, -204.0f},
                           .size = {40.0f, 40.0f, 1.0f},
                           .color = BLUE};
  renderer.set_cubes({in_the_sea});
  EXPECT_TRUE(mirrored_after(kFrames));

  renderer.set_cubes({in_the_sea, wall});
  EXPECT_TRUE(mirrored_after(1));
  EXPECT_FALSE(mirrored_after(kFrames));

  renderer.set_cubes({in_the_sea});
  EXPECT_TRUE(mirrored_after(kFrames));
}

TEST(Reflections, AreDrawnWithWaterInSightAndLeaveTheRestAsItWas) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Content content;
  content.world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  nanommo::Renderer renderer(content);
  renderer.set_terrain(nanommo::Terrain(1, nanommo::PlainShape(content.world)),
                       0);
  renderer.set_cubes({{.position = {0.0f, 1.5f, -222.0f},
                       .size = {4.0f, 3.0f, 4.0f},
                       .color = RED}});
  renderer.set_camera(kOutToSea);

  renderer.set_reflections(false);
  const std::vector<Color> without = Picture(renderer);
  EXPECT_EQ(renderer.work().reflected_draws, 0);

  renderer.set_reflections(true);
  const std::vector<Color> with = Picture(renderer);
  EXPECT_GT(renderer.work().reflected_draws, 0);
  EXPECT_FALSE(Match(with, without));

  renderer.set_reflections(false);
  EXPECT_TRUE(Match(Picture(renderer), without));

  renderer.set_reflections(true);
  Camera3D up = kOutToSea;
  up.target = {0.0f, 60.0f, -230.0f};
  renderer.set_camera(up);
  Picture(renderer);
  EXPECT_EQ(renderer.work().reflected_draws, 0);
}

}  // namespace
