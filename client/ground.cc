#include "client/ground.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kBeach = 0.6f;
constexpr float kTreeLine = 12.0f;
constexpr float kSnowLine = 19.0f;

// The y of a face's normal: below this, it's too steep for grass.
constexpr float kSteep = 0.8f;

}  // namespace

Surface SurfaceAt(float height, float up) {
  if (height < kBeach) {
    return Surface::kSand;
  }
  if (height > kSnowLine) {
    return Surface::kSnow;
  }
  if (height > kTreeLine || up < kSteep) {
    return Surface::kRock;
  }
  return Surface::kGrass;
}

Color GroundColor(const Look& look, float height, float up) {
  const auto band = [](float value, float edge, float width) {
    return std::clamp((value - edge) / width + 0.5f, 0.0f, 1.0f);
  };
  Color color = ColorLerp(look.grass, look.rock,
                          std::max(band(height, kTreeLine, 1.5f),
                                   1.0f - band(up, kSteep, 0.1f)));
  color = ColorLerp(color, look.snow, band(height, kSnowLine, 1.5f));
  return ColorLerp(color, look.sand, 1.0f - band(height, kBeach, 0.8f));
}

namespace {

// How much of each corner's own normal its faces take, over their face's,
// which blends neighbouring faces' light and keeps a little of their facets.
constexpr float kSmooth = 0.4f;

// Lighter or darker by a share, from noise that changes slowly across the
// land, and from each face's own roll, so that the ground isn't one flat
// colour and faces of one colour still stand apart a little.
Color Vary(Color color, float shade) {
  const auto scaled = [shade](unsigned char value) {
    return static_cast<unsigned char>(std::min(value * shade, 255.0f));
  };
  return {scaled(color.r), scaled(color.g), scaled(color.b), color.a};
}

}  // namespace

void AddGround(Triangles& triangles, const Terrain& terrain, const Look& look,
               int left, int top, int cells) {
  const float half_size = terrain.half_size();
  const int last = terrain.cells();
  const auto height = [&](int i, int j) {
    return terrain.Corner(std::clamp(i, 0, last), std::clamp(j, 0, last));
  };
  const auto corner = [&](int i, int j) {
    return Vector3{i * Terrain::kCell - half_size, terrain.Corner(i, j),
                   j * Terrain::kCell - half_size};
  };
  // Across the corners around it, the way the ground slopes there.
  const auto normal = [&](int i, int j) {
    return Vector3Normalize({height(i - 1, j) - height(i + 1, j),
                             2.0f * Terrain::kCell,
                             height(i, j - 1) - height(i, j + 1)});
  };
  const auto color = [&](Vector3 at, Vector3 up) {
    const float shade =
        1.0f + 0.04f * Fractal(terrain.seed() + 77, at.x / 9.0f, at.z / 9.0f, 2);
    return Vary(GroundColor(look, at.y, up.y), shade);
  };
  const auto face = [&](std::array<std::pair<int, int>, 3> ij, uint32_t hash) {
    const float own_shade =
        0.975f + 0.05f * static_cast<float>(hash & 0xff) / 255.0f;
    std::array<Vector3, 3> at;
    for (std::size_t k = 0; k < 3; ++k) {
      at[k] = corner(ij[k].first, ij[k].second);
    }
    const Vector3 flat = FaceNormal(at[0], at[1], at[2]);
    std::array<Vector3, 3> normals;
    std::array<Color, 3> colors;
    for (std::size_t k = 0; k < 3; ++k) {
      const Vector3 own = normal(ij[k].first, ij[k].second);
      normals[k] = Vector3Normalize(Vector3Lerp(flat, own, kSmooth));
      colors[k] = Vary(color(at[k], own), own_shade);
    }
    triangles.Add(at, normals, colors);
  };
  for (int j = top; j < std::min(top + cells, last); ++j) {
    for (int i = left; i < std::min(left + cells, last); ++i) {
      face({{{i, j}, {i + 1, j + 1}, {i + 1, j}}},
           Hash(terrain.seed(), 2 * i, j));
      face({{{i, j}, {i, j + 1}, {i + 1, j + 1}}},
           Hash(terrain.seed(), 2 * i + 1, j));
    }
  }
}

}  // namespace nanommo
