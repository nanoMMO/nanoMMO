#include "client/scenery/lamplight.h"

#include <cstddef>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/triangles.h"
#include "client/scenery/carpentry.h"

namespace nanommo {

namespace {

TEST(Lamplight, FallsWithDistanceAndStopsAtAWall) {
  Raised wall;
  const Frame frame;
  AddBox(wall.parts.solid, frame, {-4.0f, 0.0f, -0.3f}, {4.0f, 4.0f, 0.3f},
         GRAY);
  const std::vector<Raised> pieces = {wall};
  const Lamplight light(pieces, {{.at = {0.0f, 2.5f, 2.0f}, .reach = 8.0f}});
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  const float under = light.At({0.0f, 0.0f, 2.2f}, up).lamp;
  const float further = light.At({0.0f, 0.0f, 6.0f}, up).lamp;
  const float behind = light.At({0.0f, 0.0f, -2.0f}, up).lamp;
  EXPECT_GT(under, 0.3f);
  EXPECT_GT(under, 2.0f * further);
  EXPECT_GT(further, 0.0f);
  EXPECT_LT(behind, 0.25f * under);
  EXPECT_EQ(light.At({0.0f, 0.0f, 12.0f}, up).lamp, 0.0f);
}

TEST(Lamplight, KeepsTheLampsOfARoomInIt) {
  const Lamplight light({}, {{.at = {0.0f, 2.0f, 0.0f}, .indoors = true}});
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  const Vector3 under = {0.0f, 0.0f, 0.0f};
  using Where = Lamplight::Where;
  EXPECT_GT(light.At(under, up, Where::kIndoors).lamp, 0.3f);
  EXPECT_GT(light.At(under, up, Where::kDoorway).lamp, 0.3f);
  EXPECT_EQ(light.At(under, up, Where::kOutdoors).lamp, 0.0f);
}

TEST(Lamplight, SeesAsFarAsAWallAndPastItsEnd) {
  Raised wall;
  AddBox(wall.parts.solid, Frame{}, {4.0f, 0.0f, -3.0f}, {4.6f, 4.0f, 3.0f},
         GRAY);
  const std::vector<Raised> pieces = {wall};
  const Lamplight light(pieces, {});
  const Sight sight = light.SightFrom({0.0f, 2.0f, 0.0f}, 8.0f);
  const std::size_t quarter = sight.size() / 4;
  EXPECT_NEAR(8.0f * sight[0], 4.0f, 0.3f);
  EXPECT_EQ(sight[quarter], 1.0f);
  EXPECT_EQ(sight[2 * quarter], 1.0f);
  EXPECT_EQ(light.SightFrom({0.0f, 5.0f, 0.0f}, 8.0f)[0], 1.0f);
}

TEST(Lamplight, IsShutInUnderEavesAndOpenOutside) {
  Raised roof;
  AddBox(roof.parts.solid, Frame{}, {-3.0f, 2.0f, -3.0f}, {3.0f, 2.5f, 3.0f},
         GRAY);
  const std::vector<Raised> pieces = {roof};
  const Lamplight light(pieces, {});
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  EXPECT_GT(light.At({0.0f, 1.0f, 0.0f}, up).shut, 0.3f);
  EXPECT_LT(light.At({9.0f, 0.0f, 0.0f}, up).shut, 0.05f);
}

TEST(Lamplight, AWallShadesAsFarFromItAsToTheSides) {
  Raised roof;
  AddBox(roof.parts.solid, Frame{}, {-3.0f, 2.0f, -3.0f}, {3.0f, 2.5f, 3.0f},
         GRAY);
  const Lamplight light({roof}, {});
  const Vector3 up = {0.0f, 1.0f, 0.0f};
  for (int step = 0; step < 16; ++step) {
    const float under = 0.1f * static_cast<float>(step);
    EXPECT_GT(light.At({0.0f, 1.7f - under, 0.0f}, up).shut, 0.0f) << under;
  }
  EXPECT_EQ(light.At({0.0f, -0.5f, 0.0f}, up).shut, 0.0f);
}

TEST(Lamplight, ASmallTriangleOnAWallIsInOneLight) {
  const auto window =
      Window::Create("test", 64, 64, Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok()) << window.status();
  Triangles triangles;
  for (const float side : {0.08f, 0.4f}) {
    triangles.Add({1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, side},
                  {1.0f + side, 0.0f, 0.0f}, WHITE);
  }
  const Lamplight light({}, {{.at = {0.0f, 1.0f, 0.0f}, .reach = 6.0f}});
  light.Paint(triangles, {.walls = true});
  const Mesh mesh = triangles.Upload();
  const auto lamp = [&mesh](int corner) { return mesh.tangents[4 * corner]; };
  EXPECT_GT(lamp(0), 0.0f);
  EXPECT_EQ(lamp(0), lamp(2));
  EXPECT_GT(lamp(3), lamp(5));
  UnloadMesh(mesh);
}

}  // namespace

}  // namespace nanommo
