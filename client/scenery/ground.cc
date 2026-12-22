#include "client/scenery/ground.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

#include <raymath.h>

#include "client/scenery/ground_paint.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kBeach = 0.6f;

// The y of a face's normal, below which it's too steep for grass.
constexpr float kSteep = 0.8f;

}  // namespace

Surface SurfaceAt(float height, float up, const Belts& belts) {
  if (height < kBeach) {
    return Surface::kSand;
  }
  if (height > belts.snow) {
    return Surface::kSnow;
  }
  if (height > belts.rock || up < kSteep) {
    return Surface::kRock;
  }
  return Surface::kGrass;
}

namespace {

float Band(float value, float edge, float width) {
  return std::clamp((value - edge) / width + 0.5f, 0.0f, 1.0f);
}

float RockShare(float height, float up, const Belts& belts) {
  return std::max(Band(height, belts.rock, 1.5f),
                  1.0f - Band(up, kSteep, 0.1f));
}

float SandShare(float height) { return 1.0f - Band(height, kBeach, 0.8f); }

}  // namespace

float SnowShare(float height, const Belts& belts) {
  return Band(height, belts.snow, 1.5f);
}

float GrassShare(float height, float up, const Belts& belts) {
  return (1.0f - RockShare(height, up, belts)) *
         (1.0f - SnowShare(height, belts)) * (1.0f - SandShare(height));
}

Color GroundColor(const Look& look, float height, float up) {
  Color color =
      ColorLerp(look.grass, look.rock, RockShare(height, up, look.belts));
  color = ColorLerp(color, look.snow, SnowShare(height, look.belts));
  return ColorLerp(color, look.sand, SandShare(height));
}

namespace {

Color Vary(Color color, float shade) {
  const auto scaled = [shade](unsigned char value) {
    return static_cast<unsigned char>(std::min(value * shade, 255.0f));
  };
  return {scaled(color.r), scaled(color.g), scaled(color.b), color.a};
}

// Feet and carts leave little grass along a street.
Color Trodden(Color ground, Color earth, float inside) {
  constexpr float kVerge = 3.4f;
  const float share = std::clamp(1.0f + inside / kVerge, 0.0f, 1.0f);
  const Color dust = ColorLerp(earth, {150, 134, 108, 255}, 0.45f);
  return ColorLerp(ground, dust, 0.85f * share);
}

}  // namespace

Vector3 GroundNormal(const Terrain& terrain, int i, int j) {
  const int last = terrain.cells();
  const auto height = [&](int across, int down) {
    return terrain.Corner(std::clamp(across, 0, last),
                          std::clamp(down, 0, last));
  };
  return Vector3Normalize({height(i - 1, j) - height(i + 1, j),
                           2.0f * Terrain::kCell,
                           height(i, j - 1) - height(i, j + 1)});
}

Color PatchyGroundColor(const Terrain& terrain, const Look& look, Vector3 at,
                        float up) {
  const float shade =
      1.0f + 0.04f * Fractal(terrain.seed() + 77, at.x / 9.0f, at.z / 9.0f, 2);
  return Vary(GroundColor(look, at.y, up), shade);
}

void AddGround(Triangles& triangles, const Terrain& terrain,
               const GroundPaint& paint, const Paved& paved, Color earth,
               int left, int top, int cells, const Rectangle& built) {
  const float half_size = terrain.half_size();
  const int last = terrain.cells();
  const auto corner = [&](int i, int j) {
    const float x = i * Terrain::kCell - half_size;
    const float z = j * Terrain::kCell - half_size;
    return Vector3{x, terrain.Corner(i, j) - SunkFor(paved, x, z), z};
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
      const Vector3 own = GroundNormal(terrain, ij[k].first, ij[k].second);
      normals[k] = Vector3Normalize(Vector3Lerp(flat, own, kGroundSmooth));
      colors[k] = Vary(Trodden(paint.At(ij[k].first, ij[k].second), earth,
                               paved.Inside(at[k].x, at[k].z)),
                       own_shade);
    }
    triangles.Add(at, normals, colors);
  };
  for (int j = top; j < std::min(top + cells, last); ++j) {
    for (int i = left; i < std::min(left + cells, last); ++i) {
      if (CheckCollisionPointRec({(i + 0.5f) * Terrain::kCell - half_size,
                                  (j + 0.5f) * Terrain::kCell - half_size},
                                 built)) {
        continue;
      }
      face({{{i, j}, {i + 1, j + 1}, {i + 1, j}}},
           Hash(terrain.seed(), 2 * i, j));
      face({{{i, j}, {i, j + 1}, {i + 1, j + 1}}},
           Hash(terrain.seed(), 2 * i + 1, j));
    }
  }
}

Color EarthOf(const Look& look) {
  return ColorLerp(ColorLerp(look.grass, look.rock, 0.5f),
                   Color{62, 47, 33, 255}, 0.55f);
}

void AddMark(Triangles& triangles, const Terrain& terrain, Vector2 at,
             Vector2 way, float along, float across, Color earth, float share) {
  constexpr int kSides = 18;
  // In meters, as the mark's triangles may cut across the ground's.
  constexpr float kOver = 0.05f;
  const Vector2 side{-way.y, way.x};
  const auto point = [&](float reach, int k) {
    const float turn = 2.0f * PI * static_cast<float>(k) / kSides;
    const float x = at.x + reach * (way.x * along * 0.5f * std::cos(turn) +
                                    side.x * across * 0.5f * std::sin(turn));
    const float z = at.y + reach * (way.y * along * 0.5f * std::cos(turn) +
                                    side.y * across * 0.5f * std::sin(turn));
    return Vector3{x, terrain.Height(x, z) + kOver, z};
  };
  const auto tint = [&](float strength) {
    // 254 marks wood to the shader.
    return Color{earth.r, earth.g, earth.b,
                 static_cast<unsigned char>(
                     std::clamp(250.0f * share * strength, 0.0f, 250.0f))};
  };
  const Vector3 up{0.0f, 1.0f, 0.0f};
  const Vector3 middle{at.x, terrain.Height(at.x, at.y) + kOver, at.y};
  for (int k = 0; k < kSides; ++k) {
    const Vector3 inner = point(0.55f, k);
    const Vector3 inner_next = point(0.55f, k + 1);
    const Vector3 outer = point(1.0f, k);
    const Vector3 outer_next = point(1.0f, k + 1);
    triangles.Add({middle, inner_next, inner}, {up, up, up},
                  {tint(1.0f), tint(0.85f), tint(0.85f)});
    triangles.Add({inner, inner_next, outer_next}, {up, up, up},
                  {tint(0.85f), tint(0.85f), tint(0.0f)});
    triangles.Add({inner, outer_next, outer}, {up, up, up},
                  {tint(0.85f), tint(0.0f), tint(0.0f)});
  }
}

}  // namespace nanommo
