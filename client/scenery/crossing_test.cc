#include "client/scenery/crossing.h"

#include <algorithm>
#include <cmath>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/scenery/carpentry.h"
#include "common/content/crossing.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {
nanommo::world::World World() { return *nanommo::ReadWorld(NANOMMO_CONTENT); }

float Outside(const nanommo::Footprint& foot, float x, float z) {
  const float dx = x - foot.x;
  const float dz = z - foot.z;
  if (foot.round) {
    return std::hypot(dx, dz) - foot.half_x;
  }
  const float across =
      std::abs(dx * std::cos(foot.yaw) + dz * std::sin(foot.yaw));
  const float ahead =
      std::abs(-dx * std::sin(foot.yaw) + dz * std::cos(foot.yaw));
  return std::max(across - foot.half_x, ahead - foot.half_z);
}

}  // namespace

TEST(CrossingScene, IsEmptyInALandWithoutACrossing) {
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), 1));
  const nanommo::CrossingScene scene =
      nanommo::RaiseCrossing(terrain, nanommo::LandOf(World(), 1));
  EXPECT_TRUE(scene.pieces.empty());
  EXPECT_TRUE(scene.flames.empty());
  EXPECT_TRUE(scene.bulks.empty());
}

TEST(CrossingScene, LightsATaperAtEachPlaceInTheFile) {
  const nanommo::world::Land meadows = nanommo::LandOf(World(), 0);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), 0));
  const nanommo::CrossingScene scene = nanommo::RaiseCrossing(terrain, meadows);
  for (const nanommo::Taper& taper : nanommo::TapersOf(meadows)) {
    const auto flame = std::ranges::find_if(
        scene.flames, [&taper](const nanommo::TaperFlame& lit) {
          return std::hypot(lit.at.x - taper.x, lit.at.z - taper.z) < 1.0f;
        });
    ASSERT_NE(flame, scene.flames.end());
    EXPECT_NEAR(flame->at.y - terrain.Height(taper.x, taper.z), taper.height,
                0.8f);
  }
  EXPECT_EQ(nanommo::FlameLights(scene.flames).size(), scene.flames.size());
}

TEST(CrossingScene, StandsWherePlayersCannotWalk) {
  const nanommo::world::Land meadows = nanommo::LandOf(World(), 0);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), 0));
  const auto footprints = nanommo::FootprintsOf(meadows);
  int low = 0;
  for (const nanommo::Raised& piece :
       nanommo::RaiseCrossing(terrain, meadows).pieces) {
    for (const nanommo::Face& face : piece.parts.solid) {
      for (const Vector3& at : {face.a, face.b, face.c}) {
        const float up = at.y - terrain.Height(at.x, at.z);
        if (up < 0.7f || up > 1.8f) {
          continue;
        }
        ++low;
        const bool covered = std::ranges::any_of(
            footprints, [&at](const nanommo::Footprint& foot) {
              return Outside(foot, at.x, at.z) < 0.45f;
            });
        EXPECT_TRUE(covered)
            << at.x << ", " << at.y << ", " << at.z << ", up " << up;
      }
    }
  }
  EXPECT_GT(low, 100);
}

TEST(CrossingScene, SwingsTheBannersClearOfTheirPosts) {
  constexpr float kStrongest = 1.4f * (0.25f + 0.22f * 6.0f);
  constexpr float kPost = 0.09f;
  const nanommo::world::Land meadows = nanommo::LandOf(World(), 0);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), 0));
  const auto footprints = nanommo::FootprintsOf(meadows);
  int banners = 0;
  for (const nanommo::Raised& piece :
       nanommo::RaiseCrossing(terrain, meadows).pieces) {
    for (const nanommo::HungLine& line : piece.parts.lines) {
      const auto post = std::ranges::find_if(
          footprints, [&line](const nanommo::Footprint& foot) {
            return foot.half_x < 0.5f &&
                   std::hypot(foot.x - line.from.x, foot.z - line.from.z) <
                       1.0f;
          });
      if (post == footprints.end()) {
        continue;
      }
      const Vector2 out = {line.from.x - post->x, line.from.z - post->z};
      const float reach = std::hypot(out.x, out.y);
      ++banners;
      for (const nanommo::Face& face : line.faces) {
        for (const Vector3& at : {face.a, face.b, face.c}) {
          const float off =
              ((at.x - post->x) * out.x + (at.z - post->z) * out.y) / reach;
          EXPECT_GT(off - line.slack * kStrongest, kPost);
        }
      }
    }
  }
  EXPECT_EQ(banners, 2);
}
