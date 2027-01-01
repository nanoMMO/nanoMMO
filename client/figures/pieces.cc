#include "client/figures/pieces.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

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

// Six points, flat.
std::vector<Face> Star() {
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

// Six arms with two pairs of branches each, flat.
std::vector<Face> Flake() {
  constexpr int kArms = 6;
  constexpr float kSixth = PI / 3.0f;
  std::vector<Face> faces;
  const auto line = [&](Vector2 from, Vector2 to, float wide) {
    const Vector2 way = Vector2Normalize(Vector2Subtract(to, from));
    const Vector3 side{wide * way.y, 0.0f, -wide * way.x};
    const Vector3 root{from.x, 0.0f, from.y};
    const Vector3 tip{to.x, 0.0f, to.y};
    const Vector3 middle = Vector3Lerp(root, tip, 0.75f);
    const Vector3 left = Vector3Subtract(middle, side);
    const Vector3 right = Vector3Add(middle, side);
    faces.push_back(
        {Vector3Subtract(root, side), Vector3Add(root, side), right, WHITE});
    faces.push_back({Vector3Subtract(root, side), right, left, WHITE});
    faces.push_back({left, right, tip, WHITE});
  };
  for (int i = 0; i < kArms; ++i) {
    const float turn = kSixth * static_cast<float>(i);
    const auto toward = [&](float more, float far) {
      return Vector2{far * std::sin(turn + more), far * std::cos(turn + more)};
    };
    line({0.0f, 0.0f}, toward(0.0f, 0.5f), 0.034f);
    for (const Vector2 branch : {Vector2{0.2f, 0.13f}, {0.33f, 0.1f}}) {
      const Vector2 root = toward(0.0f, branch.x);
      for (const float side : {kSixth, -kSixth}) {
        line(root, Vector2Add(root, toward(side, branch.y)), 0.025f);
      }
    }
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

struct Pieces::Ring {
  Vector3 middle;
  float wide = 0.0f;
};

struct Pieces::Spike {
  std::vector<Ring> rings;
  Vector3 tip;
  int sides = 5;
  /// From 0 to 1, how much its sides differ in width.
  float rough = 0.35f;
};

std::vector<Pieces::Corner> Pieces::Ice(std::span<const Spike> spikes) {
  std::vector<Corner> corners;
  for (const Spike& spike : spikes) {
    const auto on = [&](std::size_t ring, int side) {
      const Ring& at = spike.rings[ring];
      const int j = side % spike.sides;
      const float turn = 2.0f * PI * static_cast<float>(j) / spike.sides +
                         0.35f * static_cast<float>(ring);
      const auto step = static_cast<float>((j * 2 + ring * 3) % 5) / 4.0f;
      const float out = at.wide * (1.0f - spike.rough * step);
      return Vector3{at.middle.x + out * std::sin(turn),
                     at.middle.y + (ring == 0 ? 0.0f : 0.12f * (step - 0.5f)),
                     at.middle.z + out * std::cos(turn)};
    };
    // The ridge runs from a to b.
    const auto add = [&](Vector3 a, Vector3 b, Vector3 across, Vector3 inside) {
      const Vector3 middle =
          Vector3Scale(Vector3Add(Vector3Add(a, b), across), 1.0f / 3.0f);
      if (Vector3DotProduct(FaceNormal(a, b, across),
                            Vector3Subtract(middle, inside)) < 0.0f) {
        std::swap(a, b);
      }
      const Vector3 normal = FaceNormal(a, b, across);
      corners.push_back(
          {.at = a, .normal = normal, .along = a.y, .off_ridge = 0.0f});
      corners.push_back(
          {.at = b, .normal = normal, .along = b.y, .off_ridge = 0.0f});
      corners.push_back({.at = across, .normal = normal, .along = across.y});
    };
    for (std::size_t r = 0; r < spike.rings.size(); ++r) {
      const bool last = r + 1 == spike.rings.size();
      const Vector3 inside =
          Vector3Lerp(spike.rings[r].middle,
                      last ? spike.tip : spike.rings[r + 1].middle, 0.4f);
      for (int j = 0; j < spike.sides; ++j) {
        if (last) {
          add(on(r, j), spike.tip, on(r, j + 1), inside);
        } else {
          add(on(r, j), on(r + 1, j), on(r, j + 1), inside);
          add(on(r, j + 1), on(r + 1, j + 1), on(r + 1, j), inside);
        }
      }
    }
  }
  return corners;
}

std::vector<VertexStream::Attribute> Pieces::Attributes() {
  return {{RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, RL_FLOAT,
           offsetof(Vertex, at)},
          {RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, 3, RL_FLOAT,
           offsetof(Vertex, normal)},
          {RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, 4, RL_UNSIGNED_BYTE,
           offsetof(Vertex, color)},
          {RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT, 4, RL_UNSIGNED_BYTE,
           offsetof(Vertex, how)}};
}

Pieces::Pieces()
    : program_("pieces.vert", "pieces.frag"),
      stream_(sizeof(Vertex), Attributes()),
      clear_stream_(sizeof(Vertex), Attributes()) {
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
  const std::array<Spike, 4> crystal = {
      Spike{.rings = {{{0.0f, 0.0f, 0.0f}, 0.4f},
                      {{0.05f, 0.34f, -0.03f}, 0.31f}},
            .tip = {-0.04f, 1.0f, 0.06f}},
      {.rings = {{{0.24f, 0.0f, 0.08f}, 0.19f}},
       .tip = {0.52f, 0.56f, 0.2f},
       .sides = 3},
      {.rings = {{{-0.2f, 0.0f, 0.16f}, 0.2f}},
       .tip = {-0.5f, 0.42f, 0.3f},
       .sides = 3},
      {.rings = {{{-0.06f, 0.0f, -0.24f}, 0.18f}},
       .tip = {-0.14f, 0.68f, -0.46f},
       .sides = 3}};
  const std::array<Spike, 1> icicle = {Spike{
      .rings = {{{0.0f, 0.0f, 0.0f}, 0.42f}, {{0.08f, 0.38f, 0.05f}, 0.26f}},
      .tip = {-0.1f, 1.0f, 0.04f},
      .sides = 3}};
  const std::array<Spike, 1> shard = {Spike{
      .rings = {{{0.0f, 0.0f, 0.0f}, 0.02f}, {{0.06f, 0.36f, 0.0f}, 0.4f}},
      .tip = {-0.12f, 1.0f, 0.1f},
      .sides = 3}};
  shapes_ = {Corners(Spindle(5, 0.5f, 1.0f), true),
             Ice(crystal),
             Ice(icicle),
             Ice(shard),
             Corners(Blade(kPetal, 0.45f), false),
             Corners(Blade(kLeaf, 0.5f), false),
             Corners(Blade(kFeather, 0.35f), false),
             Corners(Star(), false),
             Corners(Flake(), false),
             Corners(Blade(kFoil, 0.15f), false),
             Corners(Blade(kSplinter, 0.6f), false),
             Corners(Ball(0.45f), true),
             Corners(Ball(0.08f), true)};
}

std::array<uint8_t, 4> Pieces::Bytes(const How& how) {
  return {Byte(how.glow), Byte(how.gloss), Byte(how.left), Byte(how.clear)};
}

void Pieces::Add(Shape shape, const Matrix& place, Color root, Color tip,
                 const How& how) {
  const std::array<uint8_t, 4> bytes = Bytes(how);
  // For the normals of a piece that's drawn out more one way than another.
  const Matrix turned = MatrixTranspose(MatrixInvert(place));
  const std::vector<Corner>& corners = shapes_[static_cast<std::size_t>(shape)];
  std::vector<Vertex>& into = how.clear > 0.0f ? clear_ : corners_;
  if (how.clear > 0.0f) {
    panes_.push_back({.at = {place.m12, place.m13, place.m14},
                      .first = clear_.size(),
                      .count = corners.size()});
  }
  for (const Corner& corner : corners) {
    const Vector3& n = corner.normal;
    Color color = ColorLerp(root, tip, std::clamp(corner.along, 0.0f, 1.0f));
    color.a = Byte(corner.off_ridge);
    into.push_back(
        {.at = Vector3Transform(corner.at, place),
         .normal = {turned.m0 * n.x + turned.m4 * n.y + turned.m8 * n.z,
                    turned.m1 * n.x + turned.m5 * n.y + turned.m9 * n.z,
                    turned.m2 * n.x + turned.m6 * n.y + turned.m10 * n.z},
         .color = color,
         .how = bytes});
  }
}

void Pieces::Add(Vector3 a, Vector3 b, Vector3 c, Color color, const How& how) {
  Add({a, b, c}, {color, color, color}, how);
}

void Pieces::Add(const std::array<Vector3, 3>& corners,
                 const std::array<Color, 3>& colors, const How& how) {
  Add(corners, colors, std::array<How, 3>{how, how, how});
}

void Pieces::Add(const std::array<Vector3, 3>& corners,
                 const std::array<Color, 3>& colors,
                 const std::array<How, 3>& hows) {
  const Vector3 normal = FaceNormal(corners[0], corners[1], corners[2]);
  const bool clear = hows[0].clear > 0.0f;
  if (clear) {
    panes_.push_back({.at = corners[0], .first = clear_.size(), .count = 3});
  }
  std::vector<Vertex>& into = clear ? clear_ : corners_;
  for (int i = 0; i < 3; ++i) {
    into.push_back({.at = corners[i],
                    .normal = normal,
                    .color = colors[i],
                    .how = Bytes(hows[i])});
  }
}

void Pieces::Send(Vector3 eye) {
  stream_.Send(corners_.data(), static_cast<int>(corners_.size()));
  std::ranges::sort(panes_, std::ranges::greater{}, [eye](const Pane& pane) {
    return Vector3DistanceSqr(pane.at, eye);
  });
  std::vector<Vertex> sorted;
  sorted.reserve(clear_.size());
  for (const Pane& pane : panes_) {
    const auto first = clear_.begin() + static_cast<std::ptrdiff_t>(pane.first);
    sorted.insert(sorted.end(), first,
                  first + static_cast<std::ptrdiff_t>(pane.count));
  }
  clear_stream_.Send(sorted.data(), static_cast<int>(sorted.size()));
}

void Pieces::DrawStream(const VertexStream& stream) const {
  rlEnableShader(program_.shader().id);
  program_.Set("mvp",
               MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
  stream.Draw();
  rlDisableShader();
}

void Pieces::Draw(bool blended) const {
  if (corners_.empty() && clear_.empty()) {
    return;
  }
  rlDrawRenderBatchActive();
  // A petal shows both its sides.
  rlDisableBackfaceCulling();
  DrawStream(stream_);
  if (!clear_.empty() && blended) {
    // The far walls of the ice first. Neither leaves its depth, from which the
    // frame draws outlines, since the ridges are lines already. The frame's
    // alpha is the strength of the outlines, which the ice lowers for what is
    // behind it.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO,
                              RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
    rlEnableBackfaceCulling();
    rlSetCullFace(RL_CULL_FACE_FRONT);
    rlDisableDepthMask();
    DrawStream(clear_stream_);
    rlSetCullFace(RL_CULL_FACE_BACK);
    DrawStream(clear_stream_);
    rlEnableDepthMask();
    rlSetBlendMode(RL_BLEND_ALPHA);
  } else if (!clear_.empty()) {
    DrawStream(clear_stream_);
  }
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
