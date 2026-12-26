#include "client/scenery/landmarks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>
#include <raymath.h>

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

constexpr float kWalker = 2.2f;

const nanommo::world::World& World() {
  static const nanommo::world::World world =
      *nanommo::ReadWorld(NANOMMO_CONTENT);
  return world;
}

std::vector<bool> ReachedOnFoot(const nanommo::Terrain& terrain) {
  const float half = terrain.half_size();
  const int side = static_cast<int>(2.0f * half);
  std::vector<bool> reached(static_cast<std::size_t>(side) * side);
  std::vector<int> open;
  const auto visit = [&](int i, int j) {
    if (i < 0 || j < 0 || i >= side || j >= side) {
      return;
    }
    const std::size_t k = static_cast<std::size_t>(j) * side + i;
    if (!reached[k] && terrain.Walkable(static_cast<float>(i) + 0.5f - half,
                                        static_cast<float>(j) + 0.5f - half)) {
      reached[k] = true;
      open.push_back(static_cast<int>(k));
    }
  };
  for (int j = side / 2 - 6; j <= side / 2 + 6; ++j) {
    for (int i = side / 2 - 6; i <= side / 2 + 6; ++i) {
      visit(i, j);
    }
  }
  while (!open.empty()) {
    const int k = open.back();
    open.pop_back();
    visit(k % side + 1, k / side);
    visit(k % side - 1, k / side);
    visit(k % side, k / side + 1);
    visit(k % side, k / side - 1);
  }
  return reached;
}

TEST(Landmarks, StandWhereNobodyWalks) {
  int landmarks = 0;
  for (int land = 0; land < World().lands_size(); ++land) {
    const nanommo::world::Land own = nanommo::LandOf(World(), land);
    if (own.landmarks().empty()) {
      continue;
    }
    const nanommo::Terrain terrain(1 + own.seed(),
                                   nanommo::ShapeOf(World(), land));
    const std::vector<bool> reached = ReachedOnFoot(terrain);
    ASSERT_GT(std::ranges::count(reached, true), 20000) << own.name();
    const int side = static_cast<int>(2.0f * terrain.half_size());
    for (const nanommo::world::Landmark& landmark : own.landmarks()) {
      ++landmarks;
      const std::vector<nanommo::Face> faces =
          nanommo::BuildLandmark(terrain, own.stones(), landmark);
      ASSERT_FALSE(faces.empty());
      for (const nanommo::Face& face : faces) {
        for (const Vector3& corner : {face.a, face.b, face.c}) {
          ASSERT_LT(std::abs(corner.x), terrain.half_size());
          ASSERT_LT(std::abs(corner.z), terrain.half_size());
          const auto i = static_cast<int>(corner.x + terrain.half_size());
          const auto j = static_cast<int>(corner.z + terrain.half_size());
          const float ground =
              std::max(terrain.Height(corner.x, corner.z), 0.0f);
          if (corner.y < ground || corner.y > ground + kWalker) {
            continue;
          }
          EXPECT_FALSE(reached[static_cast<std::size_t>(j) * side + i])
              << own.name() << " at " << corner.x << " " << corner.z;
        }
      }
    }
  }
  EXPECT_GE(landmarks, 3);
}

TEST(Landmarks, StandClearOfTheTrees) {
  int landmarks = 0;
  for (int land = 0; land < World().lands_size(); ++land) {
    const nanommo::world::Land own = nanommo::LandOf(World(), land);
    if (own.landmarks().empty()) {
      continue;
    }
    for (const uint32_t seed : {1u, 2u, 3u}) {
      const nanommo::Terrain terrain(seed + own.seed(),
                                     nanommo::ShapeOf(World(), land));
      for (const nanommo::world::Landmark& landmark : own.landmarks()) {
        ++landmarks;
        const std::vector<nanommo::Face> faces =
            nanommo::BuildLandmark(terrain, own.stones(), landmark);
        for (const nanommo::Tree& tree : terrain.trees()) {
          float nearest = 1000.0f;
          for (const nanommo::Face& face : faces) {
            for (const Vector3& corner : {face.a, face.b, face.c}) {
              nearest = std::min(
                  nearest, std::hypot(corner.x - tree.x, corner.z - tree.z));
            }
          }
          EXPECT_GT(nearest, 1.5f)
              << own.name() << " at " << tree.x << " " << tree.z;
        }
      }
    }
  }
  EXPECT_GE(landmarks, 9);
}

TEST(Landmarks, ReachTheHeightTheyAreGiven) {
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), 0));
  nanommo::world::Landmark landmark;
  landmark.set_x(200.0f);
  landmark.set_z(-200.0f);
  landmark.set_size(14.0f);
  landmark.mutable_lighthouse()->set_light(0xFFE0A0FF);
  float highest = 0.0f;
  for (const nanommo::Face& face :
       nanommo::BuildLandmark(terrain, World().lands(0).stones(), landmark)) {
    highest = std::max({highest, face.a.y, face.b.y, face.c.y});
  }
  const float foot =
      std::max(terrain.Height(200.0f, -200.0f), nanommo::Terrain::kSeaLevel);
  EXPECT_NEAR(highest - foot, 14.0f, 0.8f);
  const Vector3 lamp = nanommo::LampOf(terrain, landmark);
  EXPECT_GT(lamp.y, foot + 9.0f);
  EXPECT_LT(lamp.y, highest);
}

}  // namespace
