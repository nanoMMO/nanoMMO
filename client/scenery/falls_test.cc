#include "client/scenery/falls.h"

#include <algorithm>
#include <memory>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"

#include "client/platform/window.h"
#include "client/render/cube.h"
#include "client/render/offscreen.h"
#include "client/render/renderer.h"
#include "client/scenery/brooks.h"
#include "client/scenery/daylight.h"
#include "client/scenery/sea.h"
#include "client/scenery/survey.h"
#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/terrain.h"

namespace {

const nanommo::world::World& World() {
  static const nanommo::world::World world =
      *nanommo::ReadWorld(NANOMMO_CONTENT);
  return world;
}

TEST(Falls, LandInWaterDeepEnoughToSplash) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  int landed = 0;
  nanommo::ProgramPool programs;
  for (int land = 0; land < World().lands_size(); ++land) {
    SCOPED_TRACE(land);
    const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), land));
    const nanommo::Falls falls(programs, terrain, nanommo::LookOf(land));
    EXPECT_GE(falls.plunges().size(), terrain.shape().falls.size());
    EXPECT_LE(falls.plunges().size(), nanommo::Sea::kMostPlunges);
    EXPECT_LT(falls.triangles(), 30000);
    for (const nanommo::Plunge& plunge : falls.plunges()) {
      EXPECT_LT(terrain.Height(plunge.at.x, plunge.at.z),
                nanommo::Terrain::kSeaLevel - 0.5f);
      ++landed;
    }
  }
  EXPECT_GE(landed, 3);
}

TEST(Falls, ClearTheCliffTheyLeave) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::ProgramPool programs;
  for (int land = 0; land < World().lands_size(); ++land) {
    SCOPED_TRACE(land);
    const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), land));
    const nanommo::Falls falls(programs, terrain, nanommo::LookOf(land));
    for (std::size_t k = 0; k < terrain.shape().falls.size(); ++k) {
      const nanommo::Fall& fall = terrain.shape().falls[k];
      const Vector3& at = falls.plunges()[k].at;
      const auto [out, across] = fall.Out(at.x, at.z);
      EXPECT_GT(out, 0.0f);
      EXPECT_LT(out, fall.pool);
      EXPECT_NEAR(across, 0.0f, 0.1f);
    }
  }
}

TEST(Falls, ShowThePlayerBehindThem) {
  constexpr int kSide = 96;
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", kSide, kSide,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Offscreen target(kSide, kSide);
  nanommo::Content content;
  content.world = World();
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), 0));
  nanommo::Renderer renderer(content);
  renderer.set_terrain(terrain, 0);
  renderer.set_shadows(false);
  const nanommo::Survey survey(terrain, nanommo::LandOf(World(), 0), 0);
  const std::vector<nanommo::Brook> brooks = nanommo::BrooksOf(terrain, survey);
  EXPECT_FALSE(brooks.empty());
  for (const nanommo::Brook& brook : brooks) {
    const nanommo::Place& lip = terrain.sky()->streams()[brook.stream].lip;
    const Vector3& foot = brook.pool.at;
    const Vector3 out =
        Vector3Normalize({foot.x - lip.x, 0.0f, foot.z - lip.z});
    const Vector3 up = {0.0f, 5.0f, 0.0f};
    const Vector3 player =
        Vector3Add(Vector3Add(foot, up), Vector3Scale(out, -5.0f));
    renderer.set_cubes({{.position = player,
                         .size = {1.0f, 1.0f, 1.0f},
                         .color = {255, 0, 255, 255},
                         .glow = 1.0f}});
    const auto shown = [&](float from, bool follows) {
      renderer.set_camera(
          {.position = Vector3Add(player, Vector3Scale(out, from)),
           .target = player,
           .up = {0.0f, 1.0f, 0.0f},
           .fovy = 50.0f,
           .projection = CAMERA_PERSPECTIVE},
          follows);
      renderer.Animate(0.1f);
      target.Render(renderer);
      const nanommo::Pixel pixel = target.ReadPixel(kSide / 2, kSide / 2);
      return pixel.r - pixel.g;
    };
    const int bare = shown(2.5f, false);
    EXPECT_GT(bare, 100);
    EXPECT_LT(shown(12.0f, false), 20);
    EXPECT_GT(shown(12.0f, true), bare / 3);
    EXPECT_LT(shown(12.0f, true), bare);
  }
}

}  // namespace
