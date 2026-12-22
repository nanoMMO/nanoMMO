#include "client/scenery/ground_map.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/scenery/atmosphere.h"
#include "client/scenery/shapes.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

constexpr int kAcross = 128;

nanommo::Terrain Land() {
  return nanommo::Terrain(
      1, nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
}

struct Panel {
  Panel(Vector3 at, Vector3 right, Vector3 up, unsigned char alpha)
      : corners{at.x,
                at.y,
                at.z,
                at.x + right.x,
                at.y + right.y,
                at.z + right.z,
                at.x + right.x + up.x,
                at.y + right.y + up.y,
                at.z + right.z + up.z,
                at.x,
                at.y,
                at.z,
                at.x + right.x + up.x,
                at.y + right.y + up.y,
                at.z + right.z + up.z,
                at.x + up.x,
                at.y + up.y,
                at.z + up.z} {
    colors.fill(255);
    for (int i = 0; i < 6; ++i) {
      colors[4 * i + 3] = alpha;
    }
  }

  Mesh mesh() {
    Mesh mesh = {};
    mesh.vertexCount = 6;
    mesh.triangleCount = 2;
    mesh.vertices = corners.data();
    mesh.colors = colors.data();
    return mesh;
  }

  std::array<float, 18> corners;
  std::array<unsigned char, 24> colors;
};

const nanommo::GroundSpot& At(const std::vector<nanommo::GroundSpot>& spots,
                              const nanommo::Terrain& terrain, float x,
                              float z) {
  const float half = terrain.half_size();
  const auto index = [&](float v) {
    return static_cast<int>((v + half) / (2.0f * half) * kAcross);
  };
  return spots[index(z) * kAcross + index(x)];
}

}  // namespace

TEST(GroundMap, IsCoveredUnderARoofAndNotUnderWhatLies) {
  const nanommo::Terrain terrain = Land();
  const float ground = terrain.Height(60.0f, 40.0f);
  const auto under = [&](float over, float across) {
    Panel panel({60.0f - across / 2, ground + over, 40.0f + across / 2},
                {across, 0.0f, 0.0f}, {0.0f, 0.0f, -across}, 255);
    const std::vector<Mesh> meshes = {panel.mesh()};
    return nanommo::SpotsOf(terrain, meshes, kAcross);
  };
  const std::vector<nanommo::GroundSpot> roofed = under(12.0f, 26.0f);
  EXPECT_GT(At(roofed, terrain, 60.0f, 40.0f).covered, 0.95f);
  EXPECT_NEAR(At(roofed, terrain, 60.0f, 75.0f).covered, 0.0f, 1e-5f);
  EXPECT_GT(At(under(3.0f, 2.0f), terrain, 60.0f, 40.0f).covered, 0.02f);
  EXPECT_NEAR(At(under(0.2f, 2.0f), terrain, 60.0f, 40.0f).covered, 0.0f,
              1e-5f);
}

TEST(GroundMap, HasTheGroundsHeightAndItsHollows) {
  const nanommo::Terrain terrain = Land();
  const std::vector<nanommo::GroundSpot> spots =
      nanommo::SpotsOf(terrain, {}, kAcross);
  const float spot = 2.0f * terrain.half_size() / kAcross;
  float deepest = 0.0f;
  for (int j = 0; j < kAcross; ++j) {
    for (int i = 0; i < kAcross; ++i) {
      const nanommo::GroundSpot& at = spots[j * kAcross + i];
      const float x = (static_cast<float>(i) + 0.5f) * spot;
      const float z = (static_cast<float>(j) + 0.5f) * spot;
      ASSERT_FLOAT_EQ(at.height,
                      std::max(terrain.Height(x - terrain.half_size(),
                                              z - terrain.half_size()),
                               nanommo::Terrain::kSeaLevel));
      ASSERT_GE(at.puddle, 0.0f);
      ASSERT_LE(at.puddle, 1.0f);
      deepest = std::max(deepest, at.hollow);
    }
  }
  EXPECT_GT(deepest, 0.3f);
  EXPECT_FLOAT_EQ(spots[0].hollow, 0.0f);
}

TEST(GroundMap, LightsAPlaceOutsideOfEachWindow) {
  Panel lit({0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
            nanommo::kLamplit);
  Panel wall({4.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 255);
  const std::vector<Mesh> meshes = {lit.mesh(), wall.mesh()};
  const std::vector<nanommo::PointLight> lights = nanommo::WindowLights(meshes);
  ASSERT_EQ(lights.size(), 1u);
  EXPECT_NEAR(lights[0].at.x, 0.5f, 1e-4f);
  EXPECT_NEAR(lights[0].at.y, 1.5f, 1e-4f);
  EXPECT_GT(lights[0].at.z, 0.5f);
  EXPECT_GT(lights[0].color[0], lights[0].color[2]);
}

TEST(GroundMap, LeavesTheGlassOfALanternToItsOwnLight) {
  Panel lantern({0.0f, 1.0f, 0.0f}, {0.1f, 0.0f, 0.0f}, {0.0f, 0.25f, 0.0f},
                nanommo::kLamplit);
  Panel window({6.0f, 1.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {0.0f, 0.5f, 0.0f},
               nanommo::kLamplit);
  const std::vector<Mesh> meshes = {lantern.mesh(), window.mesh()};
  const std::vector<nanommo::PointLight> lights = nanommo::WindowLights(meshes);
  ASSERT_EQ(lights.size(), 1u);
  EXPECT_NEAR(lights[0].at.x, 6.25f, 1e-4f);
}

TEST(GroundMap, GivesPanesTogetherOneLightAndWindowsApartTheirOwn) {
  Panel left({0.0f, 1.0f, 0.0f}, {0.4f, 0.0f, 0.0f}, {0.0f, 0.8f, 0.0f},
             nanommo::kLamplit);
  Panel right({0.5f, 1.0f, 0.0f}, {0.4f, 0.0f, 0.0f}, {0.0f, 0.8f, 0.0f},
              nanommo::kLamplit);
  Panel far({6.0f, 1.0f, 0.0f}, {0.4f, 0.0f, 0.0f}, {0.0f, 0.8f, 0.0f},
            nanommo::kLamplit);
  Mesh house = {};
  std::vector<float> corners;
  std::vector<unsigned char> colors;
  for (const Panel* panel : {&left, &right, &far}) {
    corners.insert(corners.end(), panel->corners.begin(), panel->corners.end());
    colors.insert(colors.end(), panel->colors.begin(), panel->colors.end());
  }
  house.vertexCount = 18;
  house.triangleCount = 6;
  house.vertices = corners.data();
  house.colors = colors.data();
  EXPECT_EQ(nanommo::WindowLights(std::span<const Mesh>(&house, 1)).size(), 2u);
}
