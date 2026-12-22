#include "client/figures/pieces.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"

namespace nanommo {

namespace {

uint8_t Byte(float share) {
  return static_cast<uint8_t>(
      std::lround(std::clamp(share, 0.0f, 1.0f) * 255.0f));
}

std::vector<Face> Spindle(int sides, float waist, float belly) {
  std::vector<Face> faces;
  const Vector3 middle{0.0f, waist, 0.0f};
  for (int i = 0; i < sides; ++i) {
    const auto corner = [&](int j) {
      const float turn = 2.0f * PI * static_cast<float>(j) / sides;
      return Vector3{0.5f * belly * std::sin(turn), waist,
                     0.5f * belly * std::cos(turn)};
    };
    AddFacing(faces, corner(i), corner(i + 1), {0.0f, 1.0f, 0.0f}, middle,
              WHITE);
    AddFacing(faces, corner(i + 1), corner(i), {0.0f, 0.0f, 0.0f}, middle,
              WHITE);
  }
  return faces;
}

// Six uneven sides up to a slanted point, as ice breaks.
std::vector<Face> Crystal() {
  constexpr int kSides = 6;
  constexpr std::array<float, kSides> kOut = {0.5f,  0.38f, 0.47f,
                                              0.36f, 0.5f,  0.4f};
  constexpr std::array<float, kSides> kShoulder = {0.62f, 0.78f, 0.7f,
                                                   0.56f, 0.66f, 0.74f};
  const Vector3 tip{0.06f, 1.0f, -0.05f};
  const Vector3 inside{0.0f, 0.4f, 0.0f};
  std::vector<Face> faces;
  for (int i = 0; i < kSides; ++i) {
    const auto corner = [&](int j, float share, float y) {
      const float turn = 2.0f * PI * static_cast<float>(j) / kSides;
      return Vector3{share * kOut[j % kSides] * std::sin(turn), y,
                     share * kOut[j % kSides] * std::cos(turn)};
    };
    const Vector3 a = corner(i, 0.72f, 0.0f);
    const Vector3 b = corner(i + 1, 0.72f, 0.0f);
    const Vector3 c = corner(i, 1.0f, kShoulder[i]);
    const Vector3 d = corner(i + 1, 1.0f, kShoulder[(i + 1) % kSides]);
    AddFacing(faces, a, b, c, inside, WHITE);
    AddFacing(faces, b, d, c, inside, WHITE);
    AddFacing(faces, c, d, tip, inside, WHITE);
  }
  return faces;
}

// A blade along z from -0.5 to 0.5, with half widths at the shares between.
std::vector<Face> Blade(std::span<const Vector2> widths, float fold) {
  std::vector<Face> faces;
  const auto spine = [](float z) { return Vector3{0.0f, 0.0f, z - 0.5f}; };
  Vector3 last_spine = spine(0.0f);
  Vector3 last_left = last_spine;
  Vector3 last_right = last_spine;
  for (const Vector2& width : widths) {
    const Vector3 middle = spine(width.x);
    const Vector3 left{-width.y, fold * width.y, middle.z};
    const Vector3 right{width.y, fold * width.y, middle.z};
    faces.push_back({last_spine, middle, last_left, WHITE});
    faces.push_back({last_left, middle, left, WHITE});
    faces.push_back({last_spine, last_right, middle, WHITE});
    faces.push_back({last_right, right, middle, WHITE});
    last_spine = middle;
    last_left = left;
    last_right = right;
  }
  std::erase_if(faces, [](const Face& face) {
    return Vector3Length(Vector3CrossProduct(Vector3Subtract(face.b, face.a),
                                             Vector3Subtract(face.c, face.a))) <
           1e-6f;
  });
  return faces;
}

// A six-pointed star of snow, flat.
std::vector<Face> Flake() {
  constexpr int kPoints = 6;
  std::vector<Face> faces;
  for (int i = 0; i < 2 * kPoints; ++i) {
    const auto corner = [](int j) {
      const float turn = PI * static_cast<float>(j) / kPoints;
      const float out = j % 2 == 0 ? 0.5f : 0.17f;
      return Vector3{out * std::sin(turn), 0.0f, out * std::cos(turn)};
    };
    faces.push_back({{0.0f, 0.06f, 0.0f}, corner(i), corner(i + 1), WHITE});
  }
  return faces;
}

std::vector<Face> Ball(float rough) {
  constexpr float kGolden = 1.618034f;
  std::array<Vector3, 12> corners = {
      Vector3{-1, kGolden, 0}, {1, kGolden, 0},   {-1, -kGolden, 0},
      {1, -kGolden, 0},        {0, -1, kGolden},  {0, 1, kGolden},
      {0, -1, -kGolden},       {0, 1, -kGolden},  {kGolden, 0, -1},
      {kGolden, 0, 1},         {-kGolden, 0, -1}, {-kGolden, 0, 1}};
  constexpr std::array<std::array<int, 3>, 20> kFaces = {{
      {0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
      {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
      {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
      {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1},
  }};
  for (std::size_t i = 0; i < corners.size(); ++i) {
    const float out =
        0.5f * (1.0f - rough * static_cast<float>((i * 7) % 5) / 4.0f);
    corners[i] = Vector3Scale(Vector3Normalize(corners[i]), out);
  }
  std::vector<Face> faces;
  for (const auto& [a, b, c] : kFaces) {
    AddFacing(faces, corners[a], corners[b], corners[c], {}, WHITE);
  }
  return faces;
}

}  // namespace

std::vector<Pieces::Corner> Pieces::Corners(std::span<const Face> faces,
                                            bool upright) {
  std::vector<Corner> corners;
  for (const Face& face : faces) {
    const Vector3 normal = FaceNormal(face.a, face.b, face.c);
    for (const Vector3& at : {face.a, face.b, face.c}) {
      corners.push_back(
          {.at = at, .normal = normal, .along = upright ? at.y : at.z + 0.5f});
    }
  }
  return corners;
}

Pieces::Pieces()
    : shader_(LoadGlslFiles("pieces.vert", "pieces.frag")),
      mvp_(GetShaderLocation(shader_, "mvp")),
      stream_(sizeof(Vertex), {{RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3,
                                RL_FLOAT, offsetof(Vertex, at)},
                               {RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, 3,
                                RL_FLOAT, offsetof(Vertex, normal)},
                               {RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4,
                                RL_UNSIGNED_BYTE, offsetof(Vertex, color)},
                               {RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT, 4,
                                RL_UNSIGNED_BYTE, offsetof(Vertex, how)}}) {
  constexpr std::array<Vector2, 4> kPetal = {
      Vector2{0.3f, 0.2f}, {0.65f, 0.34f}, {0.9f, 0.22f}, {1.0f, 0.04f}};
  constexpr std::array<Vector2, 5> kLeaf = {Vector2{0.18f, 0.03f},
                                            {0.35f, 0.3f},
                                            {0.55f, 0.26f},
                                            {0.8f, 0.12f},
                                            {1.0f, 0.0f}};
  constexpr std::array<Vector2, 5> kFeather = {Vector2{0.2f, 0.015f},
                                               {0.28f, 0.11f},
                                               {0.6f, 0.14f},
                                               {0.88f, 0.09f},
                                               {1.0f, 0.0f}};
  constexpr std::array<Vector2, 3> kFoil = {
      Vector2{0.2f, 0.36f}, {0.7f, 0.42f}, {1.0f, 0.1f}};
  constexpr std::array<Vector2, 2> kSplinter = {Vector2{0.25f, 0.12f},
                                                {1.0f, 0.0f}};
  shapes_ = {Corners(Spindle(5, 0.5f, 1.0f), true),
             Corners(Crystal(), true),
             Corners(Blade(kPetal, 0.45f), false),
             Corners(Blade(kLeaf, 0.5f), false),
             Corners(Blade(kFeather, 0.35f), false),
             Corners(Flake(), false),
             Corners(Blade(kFoil, 0.15f), false),
             Corners(Blade(kSplinter, 0.6f), false),
             Corners(Ball(0.45f), true),
             Corners(Ball(0.08f), true)};
}

Pieces::~Pieces() { UnloadShader(shader_); }

std::array<uint8_t, 4> Pieces::Bytes(const How& how) {
  return {Byte(how.glow), Byte(how.gloss), Byte(how.left), 0};
}

void Pieces::Add(Shape shape, const Matrix& place, Color root, Color tip,
                 const How& how) {
  const std::array<uint8_t, 4> bytes = Bytes(how);
  // For the normals of a piece that's drawn out more one way than another.
  const Matrix turned = MatrixTranspose(MatrixInvert(place));
  for (const Corner& corner : shapes_[static_cast<std::size_t>(shape)]) {
    const Vector3& n = corner.normal;
    corners_.push_back(
        {.at = Vector3Transform(corner.at, place),
         .normal = {turned.m0 * n.x + turned.m4 * n.y + turned.m8 * n.z,
                    turned.m1 * n.x + turned.m5 * n.y + turned.m9 * n.z,
                    turned.m2 * n.x + turned.m6 * n.y + turned.m10 * n.z},
         .color = ColorLerp(root, tip, std::clamp(corner.along, 0.0f, 1.0f)),
         .how = bytes});
  }
}

void Pieces::Add(Vector3 a, Vector3 b, Vector3 c, Color color, const How& how) {
  Add({a, b, c}, {color, color, color}, how);
}

void Pieces::Add(const std::array<Vector3, 3>& corners,
                 const std::array<Color, 3>& colors, const How& how) {
  const Vector3 normal = FaceNormal(corners[0], corners[1], corners[2]);
  const std::array<uint8_t, 4> bytes = Bytes(how);
  for (int i = 0; i < 3; ++i) {
    corners_.push_back(
        {.at = corners[i], .normal = normal, .color = colors[i], .how = bytes});
  }
}

void Pieces::Send() {
  stream_.Send(corners_.data(), static_cast<int>(corners_.size()));
}

void Pieces::Draw() const {
  if (corners_.empty()) {
    return;
  }
  rlDrawRenderBatchActive();
  // A petal shows both its sides.
  rlDisableBackfaceCulling();
  rlEnableShader(shader_.id);
  rlSetUniformMatrix(
      mvp_, MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
  stream_.Draw();
  rlDisableShader();
  rlEnableBackfaceCulling();
}

Matrix Laid(Vector3 at, Vector3 along, Vector3 up, Vector3 size) {
  const Vector3 z = Vector3Normalize(along);
  const Vector3 x = Vector3Normalize(Vector3CrossProduct(up, z));
  const Vector3 y = Vector3CrossProduct(z, x);
  return {x.x * size.x, y.x * size.y, z.x * size.z, at.x,
          x.y * size.x, y.y * size.y, z.y * size.z, at.y,
          x.z * size.x, y.z * size.y, z.z * size.z, at.z,
          0.0f,         0.0f,         0.0f,         1.0f};
}

Matrix Tumbled(Vector3 at, Vector3 dice, float turned, Vector3 size) {
  const Vector3 axis =
      Vector3Normalize({dice.x - 0.5f, dice.y - 0.5f, dice.z - 0.47f});
  return MatrixMultiply(
      MatrixMultiply(MatrixScale(size.x, size.y, size.z),
                     MatrixRotate(axis, turned + 2.0f * PI * dice.y)),
      MatrixTranslate(at.x, at.y, at.z));
}

}  // namespace nanommo
