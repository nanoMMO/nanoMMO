#include "client/render/cube.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

#include <raylib.h>
#include <raymath.h>

namespace nanommo {

namespace {

constexpr int kSides = 24;

// Height and half width of the shoulder below the tip.
constexpr float kShoulder = 0.2f;
constexpr float kNarrow = 0.38f;

// Orients the triangle away from the center, which works for convex shapes.
void AddOutward(Triangles& triangles, Vector3 a, Vector3 b, Vector3 c,
                Vector3 middle) {
  const Vector3 centre =
      Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3);
  if (Vector3DotProduct(FaceNormal(a, b, c), Vector3Subtract(centre, middle)) <
      0.0f) {
    std::swap(b, c);
  }
  triangles.Add(a, b, c, WHITE);
}

}  // namespace

Triangles Block() {
  Triangles block;
  const Vector3 middle{0.0f, 0.0f, 0.0f};
  for (int axis = 0; axis < 3; ++axis) {
    for (const float side : {-0.5f, 0.5f}) {
      const auto corner = [axis, side](float u, float v) {
        std::array<float, 3> at{};
        at[axis] = side;
        at[(axis + 1) % 3] = u;
        at[(axis + 2) % 3] = v;
        return Vector3{at[0], at[1], at[2]};
      };
      AddOutward(block, corner(-0.5f, -0.5f), corner(0.5f, -0.5f),
                 corner(0.5f, 0.5f), middle);
      AddOutward(block, corner(-0.5f, -0.5f), corner(0.5f, 0.5f),
                 corner(-0.5f, 0.5f), middle);
    }
  }
  return block;
}

Triangles Disc() {
  Triangles disc;
  const Vector3 middle{0.0f, 0.0f, 0.0f};
  const auto rim = [](int side, float y) {
    const float angle = 2.0f * std::numbers::pi_v<float> * side / kSides;
    return Vector3{0.5f * std::cos(angle), y, 0.5f * std::sin(angle)};
  };
  for (int side = 0; side < kSides; ++side) {
    const Vector3 top = rim(side, 0.5f);
    const Vector3 next_top = rim(side + 1, 0.5f);
    const Vector3 bottom = rim(side, -0.5f);
    const Vector3 next_bottom = rim(side + 1, -0.5f);
    AddOutward(disc, {0.0f, 0.5f, 0.0f}, top, next_top, middle);
    AddOutward(disc, bottom, next_bottom, next_top, middle);
    AddOutward(disc, bottom, next_top, top, middle);
  }
  return disc;
}

Triangles Spire() {
  Triangles spire;
  const Vector3 middle{0.0f, 0.0f, 0.0f};
  constexpr std::array<Vector2, 4> kCorners = {
      {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}};
  const Vector3 point{0.0f, 0.5f, 0.0f};
  for (std::size_t i = 0; i < kCorners.size(); ++i) {
    const Vector2 here = kCorners[i];
    const Vector2 next = kCorners[(i + 1) % kCorners.size()];
    const Vector3 low{0.5f * here.x, -0.5f, 0.5f * here.y};
    const Vector3 next_low{0.5f * next.x, -0.5f, 0.5f * next.y};
    const Vector3 high{kNarrow * here.x, kShoulder, kNarrow * here.y};
    const Vector3 next_high{kNarrow * next.x, kShoulder, kNarrow * next.y};
    AddOutward(spire, low, next_low, next_high, middle);
    AddOutward(spire, low, next_high, high, middle);
    AddOutward(spire, high, next_high, point, middle);
  }
  return spire;
}

Triangles Crystal() {
  Triangles crystal;
  const Vector3 middle{0.0f, 0.0f, 0.0f};
  constexpr int kSides = 6;
  constexpr float kBand = 0.18f;
  const Vector3 top{0.0f, 0.5f, 0.0f};
  const Vector3 bottom{0.0f, -0.5f, 0.0f};
  for (int i = 0; i < kSides; ++i) {
    const float turn = 2.0f * PI * static_cast<float>(i) / kSides;
    const float next_turn = 2.0f * PI * static_cast<float>(i + 1) / kSides;
    const Vector3 low{0.5f * std::cos(turn), -kBand, 0.5f * std::sin(turn)};
    const Vector3 high{low.x, kBand, low.z};
    const Vector3 next_low{0.5f * std::cos(next_turn), -kBand,
                           0.5f * std::sin(next_turn)};
    const Vector3 next_high{next_low.x, kBand, next_low.z};
    AddOutward(crystal, low, next_low, next_high, middle);
    AddOutward(crystal, low, next_high, high, middle);
    AddOutward(crystal, high, next_high, top, middle);
    AddOutward(crystal, next_low, low, bottom, middle);
  }
  return crystal;
}

}  // namespace nanommo
