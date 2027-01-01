#include "client/figures/outfits.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <set>
#include <vector>

#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/figures/corner_marks.h"
#include "client/platform/window.h"
#include "client/render/triangles.h"

namespace {

struct Ball {
  std::vector<Vector3> points;
  std::vector<Vector3> normals;
  std::vector<Color> colors;
  std::vector<unsigned char> bones;
  std::vector<float> weights;
  std::vector<Vector2> rounded;

  // With flat faces, whose rounded normals are as in Triangles.
  void Flatten() {
    rounded.resize(points.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
      nanommo::PackRounded(normals[i], colors[i], false, &rounded[i].x);
    }
    for (std::size_t i = 0; i < points.size(); i += 3) {
      const Vector3 flat = Vector3Normalize(
          Vector3CrossProduct(Vector3Subtract(points[i + 1], points[i]),
                              Vector3Subtract(points[i + 2], points[i])));
      const Vector3 out = Vector3DotProduct(flat, points[i]) < 0.0f
                              ? Vector3Negate(flat)
                              : flat;
      std::fill_n(normals.begin() + static_cast<std::ptrdiff_t>(i), 3, out);
    }
  }

  Mesh mesh() {
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(points.size());
    mesh.triangleCount = mesh.vertexCount / 3;
    mesh.vertices = &points[0].x;
    mesh.normals = &normals[0].x;
    mesh.colors = &colors[0].r;
    mesh.boneIndices = bones.data();
    mesh.boneWeights = weights.data();
    mesh.texcoords2 = rounded.empty() ? nullptr : &rounded[0].x;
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

TEST(Outfits, KeepsACornerOfFlatFacesOnceByItsRoundedNormal) {
  Ball ball = Round();
  ball.Flatten();

  const nanommo::Skinned welded = nanommo::Weld(ball.mesh());

  EXPECT_LT(welded.points.size(), ball.points.size() / 4);
  for (std::size_t i = 0; i < welded.points.size(); ++i) {
    ASSERT_GT(Vector3DotProduct(welded.normals[i], welded.points[i]), 0.999f);
  }
}

TEST(Outfits, KeepsCornersWithAnotherSheenApart) {
  Ball ball = Round();
  ball.Flatten();
  const std::size_t plain = nanommo::Weld(ball.mesh()).points.size();
  for (std::size_t i = 0; i < ball.points.size() / 2; ++i) {
    nanommo::PackRounded(ball.points[i], ball.colors[i], true,
                         &ball.rounded[i].x);
  }

  const nanommo::Skinned welded = nanommo::Weld(ball.mesh());

  EXPECT_GT(welded.points.size(), plain);
}

TEST(Outfits, KeepsANormalOnTheSideOfItsFace) {
  Ball ball = Round();
  ball.Flatten();
  for (Vector3& normal : ball.normals) {
    normal = Vector3Negate(normal);
  }

  const nanommo::Skinned welded = nanommo::Weld(ball.mesh());

  for (std::size_t i = 0; i < welded.points.size(); ++i) {
    ASSERT_LT(Vector3DotProduct(welded.normals[i], welded.points[i]), -0.999f);
  }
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

TEST(Outfits, MarksThePartsThatShowWear) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  Ball ball = Round();
  Mesh skin = ball.mesh();
  skin.vaoId = 9001;
  Mesh cloth = skin;
  cloth.vaoId = 9002;
  nanommo::Outfits outfits;

  const Mesh dressed = outfits.Of({{&skin, WHITE}, {&cloth, WHITE, true}});
  const Mesh bare = outfits.Of({{&skin, WHITE}, {&cloth, WHITE}});

  EXPECT_EQ(dressed.tangents[3], 2.0f);
  EXPECT_EQ(dressed.tangents[4 * dressed.vertexCount - 1], 3.0f);
  EXPECT_EQ(bare.tangents[4 * bare.vertexCount - 1], 2.0f);
  EXPECT_NE(dressed.vaoId, bare.vaoId);
}

TEST(Outfits, KeepsWhatEachCornerIsMadeOf) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 64, 64,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  Ball ball = Round();
  Mesh armor = ball.mesh();
  armor.vaoId = 9001;
  std::vector<Vector4> marks;
  for (int i = 0; i < armor.vertexCount; ++i) {
    marks.push_back(nanommo::CornerMark(
        i % 3,
        nanommo::MarkOf(i < armor.vertexCount / 2 ? nanommo::figures::LEATHER
                                                  : nanommo::figures::STEEL)));
  }
  armor.tangents = &marks[0].x;
  nanommo::Outfits outfits;

  const Mesh worn = outfits.Of({{&armor, WHITE, true}});

  std::set<float> seen;
  for (int i = 0; i < worn.vertexCount; ++i) {
    seen.insert(worn.tangents[4 * i + 3]);
  }
  EXPECT_EQ(seen, (std::set<float>{5.0f, 6.0f}));
}
