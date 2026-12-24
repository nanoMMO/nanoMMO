#include "client/figures/skin.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numeric>
#include <vector>

#include <meshoptimizer.h>
#include <raymath.h>

#include "client/figures/contour.h"
#include "client/render/spread.h"

namespace nanommo {

namespace {

constexpr int kTriangles = 6000;

Vector3 Outward(const std::vector<Solid>& solids, Vector3 p, float blend) {
  auto along = [&](Vector3 way) {
    const Vector3 step = Vector3Scale(way, 0.1f * blend);
    return 5.0f * std::log(Density(solids, Vector3Subtract(p, step), blend) /
                           Density(solids, Vector3Add(p, step), blend));
  };
  return {along({1, 0, 0}), along({0, 1, 0}), along({0, 0, 1})};
}

SkinCorner CornerAt(const std::vector<Solid>& solids, Vector3 p, float blend) {
  std::array<float, 128> pull{};
  Vector4 color{};
  float colors = 0.0f;
  for (const Solid& solid : solids) {
    const float d = Distance(solid, p) / blend;
    pull[solid.bone] += std::exp(-d);
    const float share = std::exp(-8.0f * d);
    color = Vector4Add(color, Vector4Scale(ColorNormalize(solid.color), share));
    colors += share;
  }
  std::array<unsigned char, 128> bones{};
  std::iota(bones.begin(), bones.end(), 0);
  std::ranges::partial_sort(bones, bones.begin() + 4, std::greater(),
                            [&](int bone) { return pull[bone]; });
  SkinCorner corner{
      .at = p,
      .normal = Vector3Normalize(Outward(solids, p, blend)),
      .color = ColorFromNormalized(Vector4Scale(color, 1.0f / colors))};
  float total = 0.0f;
  for (int i = 0; i < 4; ++i) {
    corner.bones[i] = bones[i];
    total += pull[bones[i]];
  }
  for (int i = 0; i < 4; ++i) {
    corner.weights[i] = pull[bones[i]] / total;
  }
  return corner;
}

}  // namespace

float Density(const std::vector<Solid>& solids, Vector3 p, float blend) {
  float sum = 0.0f;
  for (const Solid& solid : solids) {
    sum += std::exp(-Distance(solid, p) / blend);
  }
  return sum;
}

Vector3 OntoSkin(const std::vector<Solid>& solids, Vector3 p, float blend) {
  for (int step = 0; step < 3; ++step) {
    const Vector3 out = Outward(solids, p, blend);
    const float deep = blend * std::log(Density(solids, p, blend));
    p = Vector3Add(p, Vector3Scale(out, deep / Vector3LengthSqr(out)));
  }
  return p;
}

std::vector<SkinCorner> Skin(const std::vector<Solid>& solids, float blend) {
  if (solids.empty()) {
    return {};
  }
  const float cell = 0.75f * blend;
  Vector3 low = solids[0].start;
  Vector3 high = low;
  for (const Solid& solid : solids) {
    const float r = 1.5f * std::max(solid.flatten, 1.0f) *
                    std::max({solid.size.x, solid.size.y, solid.size.z});
    const Vector3 by = Vector3AddValue({r, r, r}, 4.0f * blend);
    for (const Vector3& end : {solid.start, solid.end}) {
      low = Vector3Min(low, Vector3Subtract(end, by));
      high = Vector3Max(high, Vector3Add(end, by));
    }
  }
  auto [points, faces] =
      ContourOf([&](Vector3 p) { return Density(solids, p, blend) - 1.0f; },
                low, high, cell);
  Spread(static_cast<int>(points.size()),
         [&](int i) { points[i] = OntoSkin(solids, points[i], blend); });
  faces.resize(meshopt_simplify(
      faces.data(), faces.data(), faces.size(), &points[0].x, points.size(),
      sizeof(Vector3), std::min<std::size_t>(faces.size(), 3 * kTriangles),
      0.01f));

  std::vector<SkinCorner> skin(faces.size());
  Spread(static_cast<int>(faces.size()),
         [&](int i) { skin[i] = CornerAt(solids, points[faces[i]], blend); });
  return skin;
}

}  // namespace nanommo
