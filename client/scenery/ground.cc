#include "client/scenery/ground.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/canyons.h"
#include "client/scenery/ground_paint.h"
#include "common/terrain/noise.h"
#include "common/terrain/tiles.h"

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

float RockShare(float height, float up, const Belts& belts, Layer layer) {
  switch (layer) {
    case Layer::kTurf:
      return 0.0f;
    case Layer::kRock:
      return 1.0f;
    case Layer::kMixed:
      break;
  }
  return RockShare(height, up, belts);
}

float SandShare(float height) { return 1.0f - Band(height, kBeach, 0.8f); }

}  // namespace

float SnowShare(float height, const Belts& belts) {
  return Band(height, belts.snow, 1.5f);
}

float GrassShare(float height, float up, const Belts& belts, Layer layer) {
  return (1.0f - RockShare(height, up, belts, layer)) *
         (1.0f - SnowShare(height, belts)) * (1.0f - SandShare(height));
}

float BareShare(float height, float up, const Belts& belts) {
  return RockShare(height, up, belts) * (1.0f - SnowShare(height, belts)) *
         (1.0f - SandShare(height));
}

Color GroundColor(const Look& look, float height, float up, Layer layer) {
  Color color = ColorLerp(look.grass, look.rock,
                          RockShare(height, up, look.belts, layer));
  color = ColorLerp(color, look.snow, SnowShare(height, look.belts));
  return ColorLerp(color, look.sand, SandShare(height));
}

namespace {

// Feet and carts leave little grass along a street.
Color Trodden(Color ground, Color earth, float inside) {
  constexpr float kVerge = 3.4f;
  const float share = std::clamp(1.0f + inside / kVerge, 0.0f, 1.0f);
  const Color dust = ColorLerp(earth, {150, 134, 108, 255}, 0.45f);
  return ColorLerp(ground, dust, 0.85f * share);
}

// As kSoil, kBareFrom and kBareTo of crag.glsl.
constexpr unsigned char kSoil = 185;
unsigned char BareAlpha(float bare) {
  return static_cast<unsigned char>(186 + std::lround(60.0f * bare));
}

// A triangle of the ground, whose rock and turf crag.glsl parts.
void AddLayers(Triangles& triangles, const std::array<Vector3, 3>& at,
               const std::array<Vector3, 3>& normals,
               std::array<Color, 3> colors,
               const std::array<Slope, 3>& slopes) {
  // A corner of turf alone takes the rock of this one, which has rock of one
  // color up to the edge of the turf.
  const Slope& barest = *std::ranges::max_element(slopes, {}, &Slope::bare);
  if (barest.bare <= 0.0f) {
    for (Color& color : colors) {
      color.a = kSoil;
    }
    triangles.Add(at, normals, colors);
    return;
  }
  std::array<Color, 3> turf = colors;
  for (std::size_t k = 0; k < 3; ++k) {
    const bool bare = slopes[k].bare > 0.0f;
    if (bare) {
      turf[k] = slopes[k].turf;
    }
    colors[k] = bare ? slopes[k].rock : barest.rock;
    colors[k].a = BareAlpha(slopes[k].bare);
  }
  triangles.Add(at, normals, colors);
  triangles.Cover(turf);
}

}  // namespace

Vector3 GroundNormal(const Terrain& terrain, int i, int j) {
  const int last = terrain.cells();
  const float z = terrain.corner().z + static_cast<float>(j) * Terrain::kCell;
  const TileJoin& join = terrain.shape().join;
  const auto seam = std::ranges::find(join.seams, z, &Seam::z);
  const auto height = [&](int across, int down) {
    across = std::clamp(across, 0, last);
    // Both tiles of a seam have the same normals on it.
    if (seam != join.seams.end() && down != j) {
      const Place corner = terrain.corner();
      return SeamHeight(
          terrain.seed() - join.land_seed, *seam,
          {.x = corner.x + static_cast<float>(across) * Terrain::kCell,
           .z = z + static_cast<float>(down - j) * Terrain::kCell});
    }
    return terrain.Corner(across, std::clamp(down, 0, last));
  };
  return Vector3Normalize({height(i - 1, j) - height(i + 1, j),
                           2.0f * Terrain::kCell,
                           height(i, j - 1) - height(i, j + 1)});
}

Color PatchyGroundColor(const Terrain& terrain, const Look& look, Vector3 at,
                        float up) {
  return PatchyGroundColor(terrain, OriginOf(terrain), look, at, up);
}

Color PatchyGroundColor(const Terrain& terrain, const NoiseOrigin& origin,
                        const Look& look, Vector3 at, float up, Layer layer) {
  const auto [x, z] = origin.Local(at.x, at.z);
  const float shade =
      1.0f + 0.04f * Fractal(origin.seed + 77, x / 9.0f, z / 9.0f, 2);
  return Shade(GroundColor(look, BeltHeight(terrain, at.y), up, layer), shade);
}

void AddGround(Triangles& triangles, const Terrain& terrain, const Soil& soil,
               const Paved& paved, int left, int top, int cells,
               const Courts* courts) {
  const Place from = terrain.corner();
  const int right = std::min(left + cells, terrain.cells());
  const int bottom = std::min(top + cells, terrain.cells());
  // Row by row. Up to six triangles share one.
  std::vector<Vector3> corners;
  corners.reserve(static_cast<std::size_t>(cells + 1) * (cells + 1));
  for (int j = top; j <= bottom; ++j) {
    for (int i = left; i <= right; ++i) {
      const auto [x, z] = terrain.CornerAt(i, j);
      const float y = UnderColumns(terrain, x, z, terrain.Corner(i, j));
      corners.push_back({x, y - SunkFor(paved, x, z), z});
    }
  }
  const auto corner = [&](int i, int j) {
    return corners[(j - top) * (right - left + 1) + (i - left)];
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
    std::array<Slope, 3> slopes;
    for (std::size_t k = 0; k < 3; ++k) {
      const auto [i, j] = ij[k];
      normals[k] = Vector3Normalize(
          Vector3Lerp(flat, soil.CornerUp(i, j), kGroundSmooth));
      colors[k] = Shade(soil.CornerColor(i, j), own_shade);
      slopes[k] = soil.CornerSlope(i, j);
    }
    AddLayers(triangles, at, normals, colors, slopes);
  };
  for (int j = top; j < bottom; ++j) {
    for (int i = left; i < right; ++i) {
      if (courts != nullptr &&
          courts->Cover(from.x + (i + 0.5f) * Terrain::kCell,
                        from.z + (j + 0.5f) * Terrain::kCell)) {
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
  slopes_.reserve(static_cast<std::size_t>(across_) * across_);
  ups_.reserve(static_cast<std::size_t>(across_) * across_);
  for (int j = 0; j < across_; ++j) {
    for (int i = 0; i < across_; ++i) {
      const auto [x, z] = terrain.CornerAt(i, j);
      const float inside = paved.Inside(x, z);
      colors_.push_back(Trodden(paint.At(i, j), earth, inside));
      Slope slope = paint.SlopeAt(i, j);
      slope.turf = Trodden(slope.turf, earth, inside);
      slope.rock = Trodden(slope.rock, earth, inside);
      slopes_.push_back(slope);
      ups_.push_back(GroundNormal(terrain, i, j));
    }
  }
}

Soil::Ground Soil::At(float x, float z) const {
  const Place from = terrain_.corner();
  const float across = (x - from.x) / Terrain::kCell;
  const float down = (z - from.z) / Terrain::kCell;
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
          .litter = ColorLerp(earth_, Shade(mixed, 0.62f), 0.45f),
          .up = Vector3Normalize(Vector3Lerp(flat, own, kGroundSmooth))};
}

Color EarthOf(const Look& look) {
  return ColorLerp(ColorLerp(look.grass, look.rock, 0.5f),
                   Color{62, 47, 33, 255}, 0.55f);
}

Look UnderStones(Look look, Color stone) {
  look.sand = stone;
  look.grass = stone;
  look.rock = stone;
  look.snow = stone;
  return look;
}

namespace {

// What comes off the ground at a place, which is dry earth under green grass.
Color LooseOn(const Terrain& terrain, const Look& look, Vector3 at) {
  constexpr Color kDry{190, 150, 105, 255};
  // How much more green than red a color has, as a share, to count as grass.
  constexpr float kGreen = 0.2f;
  const float height =
      BeltHeight(terrain, terrain.HeightUnder(at.x, at.y, at.z));
  const Color ground = GroundColor(look, height, 1.0f);
  const float more = static_cast<float>(ground.g - ground.r) /
                     std::max(static_cast<float>(ground.g), 1.0f);
  return ColorLerp(ground, ColorLerp(EarthOf(look), kDry, 0.5f),
                   std::clamp(more / kGreen, 0.0f, 1.0f));
}

}  // namespace

Color DustOn(const Terrain& terrain, const Look& look, Vector3 at, uint32_t i) {
  constexpr std::array<float, 2> kTones = {1.0f, 0.88f};
  const Color dust =
      ColorLerp(LooseOn(terrain, look, at), Color{255, 243, 220, 255}, 0.42f);
  return Shade(dust, kTones[i % kTones.size()]);
}

Color StoneOn(const Terrain& terrain, const Look& look, Vector3 at,
              uint32_t i) {
  constexpr std::array<float, 4> kTones = {1.0f, 0.74f, 1.2f, 0.88f};
  const Color stone = ColorLerp(look.rock, LooseOn(terrain, look, at), 0.35f);
  return Shade(stone, kTones[i % kTones.size()]);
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
