#include "client/figures/skin.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/spread.h"

namespace nanommo {

namespace {

Vector3 Outward(const std::vector<Solid>& solids, Vector3 p, float blend) {
  auto along = [&](Vector3 way) {
    const Vector3 step = Vector3Scale(way, 0.1f * blend);
    return 5.0f * std::log(Density(solids, Vector3Subtract(p, step), blend) /
                           Density(solids, Vector3Add(p, step), blend));
  };
  return {along({1, 0, 0}), along({0, 1, 0}), along({0, 0, 1})};
}

SkinCorner CornerAt(const std::vector<Solid>& solids, Vector3 p, float blend) {
  const auto nearest = std::ranges::min_element(
      solids, {}, [p](const Solid& solid) { return Distance(solid, p); });
  return {.at = p,
          .normal = Vector3Normalize(Outward(solids, p, blend)),
          .color = nearest->color,
          .bones = {static_cast<unsigned char>(nearest->bone)},
          .weights = {1.0f}};
}

}

float Density(const std::vector<Solid>& solids, Vector3 p, float blend) {
  float sum = 0.0f;
  for (const Solid& solid : solids) {
    sum += std::exp(-Distance(solid, p) / blend);
  }
  return sum;
}

std::vector<SkinCorner> Skin(const std::vector<Solid>& solids, float blend) {
  if (solids.empty()) {
    return {};
  }
  const float cell = 0.75f * blend;
  Vector3 low = solids[0].start;
  Vector3 high = low;
  for (const Solid& solid : solids) {
    const float r = 1.5f * std::max({solid.size.x, solid.size.y, solid.size.z});
    const Vector3 by = Vector3AddValue({r, r, r}, 4.0f * blend);
    for (const Vector3& end : {solid.start, solid.end}) {
      low = Vector3Min(low, Vector3Subtract(end, by));
      high = Vector3Max(high, Vector3Add(end, by));
    }
  }
  const Vector3 size = Vector3Scale(Vector3Subtract(high, low), 1.0f / cell);
  const int nx = static_cast<int>(size.x) + 2;
  const int ny = static_cast<int>(size.y) + 2;
  const int nz = static_cast<int>(size.z) + 2;
  auto place = [&](float x, float y, float z) {
    return Vector3Add(low, {x * cell, y * cell, z * cell});
  };

  std::vector<float> density(static_cast<std::size_t>(nx) * ny * nz);
  Spread(nz, [&](int z) {
    for (int y = 0; y < ny; ++y) {
      for (int x = 0; x < nx; ++x) {
        density[x + nx * (y + ny * z)] = Density(solids, place(x, y, z), blend);
      }
    }
  });

  std::vector<Vector3> points;
  std::vector<unsigned int> faces;
  std::vector<int> corner(density.size(), -1);
  auto in_cell = [&](int i) {
    if (corner[i] < 0) {
      corner[i] = static_cast<int>(points.size());
      points.push_back(
          place(i % nx + 0.5f, i / nx % ny + 0.5f, i / (nx * ny) + 0.5f));
    }
    return static_cast<unsigned int>(corner[i]);
  };
  const std::array<int, 3> stride = {1, nx, nx * ny};
  for (int i = 0; i + stride[2] < std::ssize(density); ++i) {
    const bool inside = density[i] > 1.0f;
    for (int axis = 0; axis < 3; ++axis) {
      if (inside == (density[i + stride[axis]] > 1.0f)) {
        continue;
      }
      int u = stride[(axis + 1) % 3];
      int v = stride[(axis + 2) % 3];
      if (!inside) {
        std::swap(u, v);
      }
      const unsigned int a = in_cell(i);
      const unsigned int c = in_cell(i - u - v);
      faces.insert(faces.end(), {a, in_cell(i - u), c, a, c, in_cell(i - v)});
    }
  }
  std::vector<SkinCorner> skin(faces.size());
  Spread(static_cast<int>(faces.size()),
         [&](int i) { skin[i] = CornerAt(solids, points[faces[i]], blend); });
  return skin;
}

}
