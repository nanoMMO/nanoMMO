#include "client/render/triangles.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/shared_mesh.h"

namespace {

Vector3 Unpacked(const float* packed) {
  const float code = std::abs(packed[0]);
  const float x = (std::floor(code / 4096.0f) - 1.0f) / 2047.0f - 1.0f;
  const float y = (std::fmod(code, 4096.0f) - 1.0f) / 2047.0f - 1.0f;
  Vector3 normal{x, y, 1.0f - std::abs(x) - std::abs(y)};
  if (normal.z < 0.0f) {
    normal.x = (1.0f - std::abs(y)) * (x >= 0.0f ? 1.0f : -1.0f);
    normal.y = (1.0f - std::abs(x)) * (y >= 0.0f ? 1.0f : -1.0f);
  }
  return Vector3Normalize(normal);
}

Color Painted(const float* packed) {
  const int code = static_cast<int>(packed[1]);
  return {static_cast<unsigned char>(code >> 16),
          static_cast<unsigned char>(code >> 8 & 0xFF),
          static_cast<unsigned char>(code & 0xFF), 255};
}

class Rounded : public testing::Test {
 protected:
  Rounded()
      : window_(nanommo::Window::Create(
            "test", 32, 32, nanommo::Window::Visibility::kHidden)) {}

  absl::StatusOr<std::unique_ptr<nanommo::Window>> window_;
};

TEST(PackRounded, GivesTheNormalBackWithinAThirdOfADegree) {
  for (const Vector3 normal :
       {Vector3{0.0f, 1.0f, 0.0f}, Vector3{0.0f, -1.0f, 0.0f},
        Vector3{1.0f, 0.0f, 0.0f}, Vector3{0.0f, 0.0f, -1.0f},
        Vector3Normalize({0.3f, -0.8f, 0.52f}),
        Vector3Normalize({-0.7f, 0.1f, -0.7f})}) {
    std::array<float, 2> packed{};
    nanommo::PackRounded(normal, WHITE, false, packed.data());

    EXPECT_GT(Vector3DotProduct(Unpacked(packed.data()), normal), 0.99998f);
    EXPECT_GT(packed[0], 4096.5f);
  }
}

TEST(PackRounded, KeepsTheColorAndMarksHairByTheSign) {
  std::array<float, 2> packed{};

  nanommo::PackRounded({0.0f, 1.0f, 0.0f}, {12, 200, 255, 255}, true,
                       packed.data());

  EXPECT_LT(packed[0], -4096.5f);
  EXPECT_EQ(Painted(packed.data()).r, 12);
  EXPECT_EQ(Painted(packed.data()).g, 200);
  EXPECT_EQ(Painted(packed.data()).b, 255);
}

TEST(RoundedNormal, GivesThePackedOneOrTheFlatOneWithoutIt) {
  const Vector3 normal = Vector3Normalize({0.3f, -0.8f, 0.52f});
  const Vector3 flat{0.0f, 1.0f, 0.0f};
  std::array<float, 2> packed{};

  EXPECT_EQ(nanommo::RoundedNormal(packed.data(), flat).y, 1.0f);
  for (const bool sheen : {false, true}) {
    nanommo::PackRounded(normal, WHITE, sheen, packed.data());

    EXPECT_GT(
        Vector3DotProduct(nanommo::RoundedNormal(packed.data(), flat), normal),
        0.99998f);
  }
}

TEST(PackGrounded, KeepsTheNormalTheGroundsColorAndTheHeight) {
  const Vector3 normal = Vector3Normalize({0.3f, 0.8f, -0.52f});
  for (const float over : {-0.5f, -0.1f, 0.0f, 0.37f, 2.0f, 5.8f}) {
    std::array<float, 2> packed{};

    nanommo::PackGrounded(normal, {12, 200, 255, 255}, over, packed.data());

    EXPECT_GT(Vector3DotProduct(Unpacked(packed.data()), normal), 0.99998f);
    ASSERT_LT(packed[1], 0.0f);
    const int code = static_cast<int>(-packed[1]) - 1;
    EXPECT_NEAR((code >> 11 & 31) * 255.0f / 31.0f, 12.0f, 8.3f);
    EXPECT_NEAR((code >> 5 & 63) * 255.0f / 63.0f, 200.0f, 4.1f);
    EXPECT_NEAR((code & 31) * 255.0f / 31.0f, 255.0f, 8.3f);
    EXPECT_NEAR((code >> 16) / 40.0f - 0.5f, over, 0.0126f);
  }
}

TEST(PackGrounded, HoldsHeightsOutOfItsReach) {
  std::array<float, 2> packed{};

  nanommo::PackGrounded({0.0f, 1.0f, 0.0f}, WHITE, 40.0f, packed.data());
  EXPECT_EQ((static_cast<int>(-packed[1]) - 1) >> 16, 255);

  nanommo::PackGrounded({0.0f, 1.0f, 0.0f}, WHITE, -40.0f, packed.data());
  EXPECT_EQ((static_cast<int>(-packed[1]) - 1) >> 16, 0);
}

TEST(PackRounded, IsTintedAsTheColorIs) {
  std::array<float, 2> packed{};
  nanommo::PackRounded({0.0f, 1.0f, 0.0f}, {200, 100, 50, 255}, false,
                       packed.data());
  const Color tint{128, 255, 0, 255};

  packed[1] = nanommo::TintRounded(packed[1], tint);

  const Color expected = ColorTint({200, 100, 50, 255}, tint);
  EXPECT_EQ(Painted(packed.data()).r, expected.r);
  EXPECT_EQ(Painted(packed.data()).g, expected.g);
  EXPECT_EQ(Painted(packed.data()).b, expected.b);
}

TEST_F(Rounded, TwoFacesThatMeetGentlyShareANormalAndAColorAlongTheirEdge) {
  nanommo::Triangles triangles;
  triangles.Add({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.2f, 0.0f},
                {100, 150, 60, 255});
  triangles.Add({0.0f, 0.0f, 0.0f}, {-1.0f, 0.2f, 0.0f}, {0.0f, 0.0f, 1.0f},
                {120, 170, 80, 255});

  Mesh mesh = triangles.Upload();

  ASSERT_NE(mesh.texcoords2, nullptr);
  const Vector3 shared = Unpacked(mesh.texcoords2);
  EXPECT_NEAR(shared.x, 0.0f, 0.01f);
  EXPECT_NEAR(shared.y, 1.0f, 0.01f);
  EXPECT_GT(Vector3DotProduct(shared, Unpacked(mesh.texcoords2 + 2 * 3)),
            0.9999f);
  EXPECT_NEAR(Painted(mesh.texcoords2).r, 110, 1);
  EXPECT_NEAR(Painted(mesh.texcoords2).g, 160, 1);
  const Vector3 alone = Unpacked(mesh.texcoords2 + 2 * 2);
  EXPECT_LT(alone.x, -0.1f);
  EXPECT_EQ(Painted(mesh.texcoords2 + 2 * 2).r, 100);
  UnloadMesh(mesh);
}

TEST_F(Rounded, CornersOfAWideSurfaceShareTheNormalOfTheirPlace) {
  constexpr int kAcross = 80;
  const auto at = [](int x, int z) {
    const auto east = static_cast<float>(x);
    const auto south = static_cast<float>(z);
    return Vector3{east, 0.3f * std::sin(0.7f * east + 0.4f * south), south};
  };
  nanommo::Triangles triangles;
  for (int x = 0; x < kAcross; ++x) {
    for (int z = 0; z < kAcross; ++z) {
      triangles.Add(at(x, z), at(x, z + 1), at(x + 1, z), WHITE);
      triangles.Add(at(x + 1, z), at(x, z + 1), at(x + 1, z + 1), WHITE);
    }
  }

  const Mesh mesh = triangles.Upload();

  std::map<std::pair<float, float>, std::set<float>> normals;
  for (int corner = 0; corner < mesh.vertexCount; ++corner) {
    const float* place = mesh.vertices + 3 * corner;
    normals[{place[0], place[2]}].insert(mesh.texcoords2[2 * corner]);
  }
  EXPECT_EQ(normals.size(), (kAcross + 1) * (kAcross + 1));
  for (const auto& [place, packed] : normals) {
    EXPECT_EQ(packed.size(), 1u) << place.first << ", " << place.second;
  }
  UnloadMesh(mesh);
}

TEST_F(Rounded, ASharpEdgeAndAnotherPaintStayAsTheyAre) {
  nanommo::Triangles triangles;
  triangles.Add({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f},
                {230, 230, 220, 255});
  triangles.Add({0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f},
                {230, 230, 220, 255});
  triangles.Add({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f},
                {200, 40, 40, 255});

  Mesh mesh = triangles.Upload();

  EXPECT_GT(Unpacked(mesh.texcoords2).y, 0.999f);
  EXPECT_GT(Unpacked(mesh.texcoords2 + 2 * 3).x, 0.999f);
  EXPECT_GT(Unpacked(mesh.texcoords2 + 2 * 6).y, 0.999f);
  EXPECT_EQ(Painted(mesh.texcoords2).r, 230);
  EXPECT_EQ(Painted(mesh.texcoords2 + 2 * 6).r, 200);
  EXPECT_EQ(Painted(mesh.texcoords2 + 2 * 6).g, 40);
  UnloadMesh(mesh);
}

TEST_F(Rounded, APartOfABallLooksOutOfItsMiddleInItsColor) {
  nanommo::Triangles triangles;
  const nanommo::Triangles::Ball ball{.middle = {0.0f, 5.0f, 0.0f},
                                      .color = {90, 140, 70, 252}};
  triangles.Add({3.0f, 5.0f, 0.0f}, {3.0f, 6.0f, 0.0f}, {3.0f, 5.0f, 1.0f},
                {200, 120, 40, 252}, ball);
  triangles.Add({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f},
                {200, 120, 40, 252});

  Mesh mesh = triangles.Upload();

  EXPECT_GT(Unpacked(mesh.texcoords2).x, 0.999f);
  EXPECT_EQ(Painted(mesh.texcoords2).g, 140);
  EXPECT_GT(Unpacked(mesh.texcoords2 + 2 * 3).y, 0.999f);
  EXPECT_EQ(Painted(mesh.texcoords2 + 2 * 3).g, 120);
  EXPECT_EQ(mesh.normals[0], 1.0f);
  EXPECT_EQ(mesh.colors[0], 200);
  UnloadMesh(mesh);
}

TEST_F(Rounded, TurfOverRockIsTheSecondColorOfItsCorners) {
  constexpr Color kRock{128, 120, 112, 200};
  constexpr Color kTurf{106, 162, 70, 255};
  nanommo::Triangles triangles;
  triangles.Add({0, 0, 0}, {0, 0, 1}, {1, 0, 0}, kTurf);
  triangles.Add({1, 0, 0}, {0, 0, 1}, {1, 0, 1}, kRock);
  triangles.Cover({kTurf, kTurf, kTurf});
  const Mesh mesh = triangles.Upload();
  for (int corner = 0; corner < 6; ++corner) {
    EXPECT_EQ(ColorToInt(Painted(mesh.texcoords2 + 2 * corner)),
              ColorToInt(kTurf));
  }
  EXPECT_EQ(mesh.colors[4 * 3 + 3], kRock.a);
  UnloadMesh(mesh);
}

TEST_F(Rounded, OnlyBarkHasAPlaceOnItsLimb) {
  nanommo::Triangles triangles;
  triangles.Add({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f},
                WHITE);
  Mesh plain = triangles.Upload();
  triangles.Add({0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f},
                WHITE);
  triangles.Grain(
      {Vector2{65.0f, 0.5f}, Vector2{66.0f, 1.5f}, Vector2{67.0f, 2.5f}});

  Mesh mesh = triangles.Upload();

  EXPECT_EQ(plain.texcoords, nullptr);
  ASSERT_NE(mesh.texcoords, nullptr);
  EXPECT_EQ(mesh.texcoords[0], 0.0f);
  EXPECT_EQ(mesh.texcoords[2 * 3], 65.0f);
  EXPECT_EQ(mesh.texcoords[2 * 5 + 1], 2.5f);
  UnloadMesh(plain);
  UnloadMesh(mesh);
}

TEST(AddFacing, TurnsTheGrainWithTheCorners) {
  const Vector3 a{0.0f, 0.0f, 0.0f};
  const Vector3 b{0.0f, 0.0f, 1.0f};
  const Vector3 c{1.0f, 0.0f, 0.0f};
  const std::array<Vector2, 3> grain = {
      Vector2{1.0f, 0.0f}, Vector2{2.0f, 0.0f}, Vector2{3.0f, 0.0f}};
  std::vector<nanommo::Face> faces;

  nanommo::AddFacing(faces, a, b, c, {0.0f, -1.0f, 0.0f}, WHITE, grain);
  nanommo::AddFacing(faces, a, b, c, {0.0f, 1.0f, 0.0f}, WHITE, grain);

  for (const nanommo::Face& face : faces) {
    EXPECT_EQ(face.grain[0].x, 1.0f);
    EXPECT_EQ(face.grain[1].x, face.b.z > 0.5f ? 2.0f : 3.0f);
    EXPECT_EQ(face.grain[2].x, face.c.z > 0.5f ? 2.0f : 3.0f);
  }
  EXPECT_NE(faces[0].b.z, faces[1].b.z);
}

std::vector<Color> PictureOf(const Mesh& mesh) {
  constexpr int kSide = 32;
  const RenderTexture2D target = LoadRenderTexture(kSide, kSide);
  Material material = LoadMaterialDefault();
  BeginTextureMode(target);
  ClearBackground(BLACK);
  BeginMode3D({.position = {0.0f, 0.0f, 4.0f},
               .target = {},
               .up = {0.0f, 1.0f, 0.0f},
               .fovy = 45.0f,
               .projection = CAMERA_PERSPECTIVE});
  DrawMesh(mesh, material, MatrixIdentity());
  EndMode3D();
  EndTextureMode();
  const Image image = LoadImageFromTexture(target.texture);
  const Color* pixels = static_cast<const Color*>(image.data);
  std::vector<Color> picture(pixels, pixels + kSide * kSide);
  UnloadImage(image);
  MemFree(material.maps);
  UnloadRenderTexture(target);
  return picture;
}

TEST_F(Rounded, AMeshIsDrawnTheSameWithoutItsCopiesInRam) {
  nanommo::Triangles triangles;
  triangles.Add({-1.0f, -1.0f, 0.0f}, {1.0f, -1.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
                {100, 150, 60, 255});
  nanommo::SharedMesh shared;
  const Vector3 front{0.0f, 0.0f, 1.0f};
  shared.Face(shared.Add({-1.0f, -1.0f, 0.0f}, front, RED),
              shared.Add({1.0f, -1.0f, 0.0f}, front, GREEN),
              shared.Add({0.0f, 1.0f, 0.0f}, front, BLUE));
  for (Mesh mesh : {triangles.Upload(), shared.Upload()}) {
    const std::vector<Color> before = PictureOf(mesh);

    nanommo::FreeCopies(&mesh);

    EXPECT_EQ(mesh.vertices, nullptr);
    EXPECT_EQ(mesh.normals, nullptr);
    EXPECT_EQ(mesh.colors, nullptr);
    const std::vector<Color> after = PictureOf(mesh);
    EXPECT_TRUE(std::ranges::equal(before, after, ColorIsEqual));
    EXPECT_FALSE(ColorIsEqual(after[16 * 32 + 16], BLACK));
    UnloadMesh(mesh);
  }
}

}  // namespace
