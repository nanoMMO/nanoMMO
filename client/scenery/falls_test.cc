#include "client/scenery/falls.h"

#include <absl/status/statusor.h>

#include <algorithm>
#include <memory>

#include <gtest/gtest.h>
#include <raylib.h>

#include "client/platform/window.h"
#include "client/scenery/daylight.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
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
  for (int land = 0; land < World().lands_size(); ++land) {
    SCOPED_TRACE(land);
    const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), land));
    const nanommo::Falls falls(terrain, nanommo::LookOf(land));
    EXPECT_GE(falls.plunges().size(), terrain.shape().falls.size());
    EXPECT_LT(falls.triangles(), 20000);
    for (const nanommo::Plunge& plunge : falls.plunges()) {
      EXPECT_LT(terrain.Height(plunge.at.x, plunge.at.z),
                nanommo::Terrain::kSeaLevel - 0.5f);
      ++landed;
    }
  }
  EXPECT_GE(landed, 4);
}

TEST(Falls, ClearTheCliffTheyLeave) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  for (int land = 0; land < World().lands_size(); ++land) {
    SCOPED_TRACE(land);
    const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), land));
    const nanommo::Falls falls(terrain, nanommo::LookOf(land));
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

}  // namespace
