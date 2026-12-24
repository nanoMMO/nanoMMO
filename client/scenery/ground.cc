#include "client/scenery/ground.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

#include <raymath.h>

#include "client/scenery/canyons.h"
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

float BeltHeight(const Terrain& terrain, float height) {
  constexpr float kGrassy = 4.0f;
  return terrain.hovering() ? kGrassy : height;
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
  return Vary(GroundColor(look, BeltHeight(terrain, at.y), up), shade);
}

void AddGround(Triangles& triangles, const Terrain& terrain, const Soil& soil,
               const Paved& paved, int left, int top, int cells,
               const Courts* courts) {
  const float half_size = terrain.half_size();
  const int last = terrain.cells();
  const auto corner = [&](int i, int j) {
    const float x = i * Terrain::kCell - half_size;
    const float z = j * Terrain::kCell - half_size;
    const float y = UnderColumns(terrain, x, z, terrain.Corner(i, j));
    return Vector3{x, y - SunkFor(paved, x, z), z};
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
      const Vector3 own = soil.CornerUp(ij[k].first, ij[k].second);
      normals[k] = Vector3Normalize(Vector3Lerp(flat, own, kGroundSmooth));
      colors[k] = Vary(soil.CornerColor(ij[k].first, ij[k].second), own_shade);
    }
    triangles.Add(at, normals, colors);
  };
  for (int j = top; j < std::min(top + cells, last); ++j) {
    for (int i = left; i < std::min(left + cells, last); ++i) {
      if (courts != nullptr &&
          courts->Cover((i + 0.5f) * Terrain::kCell - half_size,
                        (j + 0.5f) * Terrain::kCell - half_size)) {
        continue;
      }
      face({{{i, j}, {i + 1, j + 1}, {i + 1, j}}},
           Hash(terrain.seed(), 2 * i, j));
      face({{{i, j}, {i, j + 1}, {i + 1, j + 1}}},
           Hash(terrain.seed(), 2 * i + 1, j));
    }
  }
}

Soil::Soil(const Terrain& terrain, const GroundPaint& paint, const Paved& paved,
           Color earth)
    : terrain_(terrain), earth_(earth), across_(terrain.cells() + 1) {
  colors_.reserve(static_cast<std::size_t>(across_) * across_);
  ups_.reserve(static_cast<std::size_t>(across_) * across_);
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      colors_.push_back(
          Trodden(paint.At(i, j), earth,
                  paved.Inside(i * Terrain::kCell - terrain.half_size(),
                               j * Terrain::kCell - terrain.half_size())));
      ups_.push_back(GroundNormal(terrain, i, j));
    }
  }
}

Soil::Ground Soil::At(float x, float z) const {
  const float across = (x + terrain_.half_size()) / Terrain::kCell;
  const float down = (z + terrain_.half_size()) / Terrain::kCell;
  const int i =
      std::clamp(static_cast<int>(std::floor(across)), 0, across_ - 2);
  const int j = std::clamp(static_cast<int>(std::floor(down)), 0, across_ - 2);
  const float u = std::clamp(across - static_cast<float>(i), 0.0f, 1.0f);
  const float v = std::clamp(down - static_cast<float>(j), 0.0f, 1.0f);
  // The cell's two triangles meet as Terrain::Height has them.
  const bool right = u >= v;
  const std::array<std::pair<int, int>, 3> corners = {
      {{i, j},
       {i + 1, j + 1},
       right ? std::pair(i + 1, j) : std::pair(i, j + 1)}};
  const std::array<float, 3> shares = {1.0f - std::max(u, v), std::min(u, v),
                                       std::abs(u - v)};
  Vector3 color{};
  Vector3 own{};
  std::array<Vector3, 3> at;
  for (std::size_t k = 0; k < 3; ++k) {
    const auto [a, b] = corners[k];
    const Color there = CornerColor(a, b);
    color = Vector3Add(color, Vector3Scale({static_cast<float>(there.r),
                                            static_cast<float>(there.g),
                                            static_cast<float>(there.b)},
                                           shares[k]));
    own = Vector3Add(own, Vector3Scale(CornerUp(a, b), shares[k]));
    at[k] = {a * Terrain::kCell, terrain_.Corner(a, b), b * Terrain::kCell};
  }
  Vector3 flat = FaceNormal(at[0], at[1], at[2]);
  flat = flat.y < 0.0f ? Vector3Negate(flat) : flat;
  const auto channel = [](float value) {
    return static_cast<unsigned char>(std::lround(value));
  };
  const Color mixed{channel(color.x), channel(color.y), channel(color.z), 255};
  return {.color = mixed,
          .litter = ColorLerp(earth_, Vary(mixed, 0.62f), 0.45f),
          .up = Vector3Normalize(Vector3Lerp(flat, own, kGroundSmooth))};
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
