#include "client/figures/outfits.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"

namespace {

struct Ball {
  std::vector<Vector3> points;
  std::vector<Vector3> normals;
  std::vector<Color> colors;
  std::vector<unsigned char> bones;
  std::vector<float> weights;

  Mesh mesh() {
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(points.size());
    mesh.triangleCount = mesh.vertexCount / 3;
    mesh.vertices = &points[0].x;
    mesh.normals = &normals[0].x;
    mesh.colors = &colors[0].r;
    mesh.boneIndices = bones.data();
    mesh.boneWeights = weights.data();
    return mesh;
  }
};

Ball Round() {
  constexpr int kAround = 48;
  constexpr int kDown = 24;
  const auto at = [](int i, int j) {
    const float turn = 2.0f * PI * (i % kAround) / kAround;
    const float down = PI * j / kDown;
    return Vector3{std::sin(down) * std::cos(turn), std::cos(down),
                   std::sin(down) * std::sin(turn)};
  };
  Ball ball;
  const auto face = [&](Vector3 a, Vector3 b, Vector3 c) {
    for (const Vector3& corner : {a, b, c}) {
      ball.points.push_back(corner);
      ball.normals.push_back(corner);
      ball.colors.push_back({200, 100, 50, 255});
      ball.bones.insert(ball.bones.end(), {3, 0, 0, 0});
      ball.weights.insert(ball.weights.end(), {1.0f, 0.0f, 0.0f, 0.0f});
    }
  };
  for (int j = 0; j < kDown; ++j) {
    for (int i = 0; i < kAround; ++i) {
      if (j > 0) {
        face(at(i, j), at(i + 1, j), at(i + 1, j + 1));
      }
      if (j + 1 < kDown) {
        face(at(i, j), at(i + 1, j + 1), at(i, j + 1));
      }
    }
  }
  return ball;
}

}  // namespace

TEST(Outfits, KeepsACornerThatFacesShareOnce) {
  Ball ball = Round();
  const Mesh mesh = ball.mesh();

  const nanommo::Skinned welded = nanommo::Weld(mesh);

  EXPECT_EQ(welded.faces.size(), ball.points.size());
  EXPECT_LT(welded.points.size(), ball.points.size() / 4);
  EXPECT_EQ(welded.bones.size(), welded.points.size());
  EXPECT_EQ(welded.bones[0][0], 3);
}

TEST(Outfits, NumbersTheThreeCornersOfEachFace) {
  Ball ball = Round();

  const nanommo::Skinned welded = nanommo::Weld(ball.mesh());

  for (std::size_t face = 0; face < welded.faces.size(); face += 3) {
    int numbers = 0;
    for (std::size_t i = face; i < face + 3; ++i) {
      numbers |= 1 << welded.nths[welded.faces[i]];
    }
    ASSERT_EQ(numbers, 0b111) << "face " << face / 3;
  }
}

TEST(Outfits, JoinsPartsInTheirColors) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  Ball ball = Round();
  Mesh first = ball.mesh();
  first.vaoId = 9001;
  Mesh second = first;
  second.vaoId = 9002;
  nanommo::Outfits outfits;
  const std::vector<nanommo::Outfits::Part> parts = {{&first, RED},
                                                     {&second, WHITE}};

  const Mesh joined = outfits.Of(parts);

  EXPECT_EQ(joined.triangleCount, 2 * first.triangleCount);
  EXPECT_LT(joined.vertexCount, first.vertexCount);
  EXPECT_NE(joined.colors[0], joined.colors[4 * (joined.vertexCount - 1)]);
  EXPECT_EQ(outfits.Of(parts).vaoId, joined.vaoId);
}
