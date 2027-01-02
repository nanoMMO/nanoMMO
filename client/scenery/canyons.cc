#include "client/scenery/canyons.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/castle/forts.h"
#include "client/scenery/shapes.h"
#include "common/content/world.h"
#include "common/terrain/fort.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// In meters, from a column's middle to the corners, and half way to a
// neighbor's middle over the cosine of 30 degrees.
constexpr float kColumn = 1.12f;
constexpr float kApart = 1.08f;
// Meters into the rock. The stubs stand in front of the wall.
constexpr float kDeep = 7.5f;
constexpr float kStubs = -0.35f;
constexpr float kFront = 0.15f;
// Up to here a column has whole sides, for a view with the neighbors cut.
constexpr float kWhole = 2.4f;
// How far down a gap between two columns shows.
constexpr float kGap = 0.4f;

// The steps to a column's neighbors, in the order of the sides.
constexpr std::array<std::pair<int, int>, 6> kNeighbours = {
    {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}}};

struct Column {
  float height = 0.0f;
  // Meters into the rock.
  float out = 0.0f;
  // Of the top, in meters a meter.
  Vector2 slope{};

  float At(Vector2 off) const {
    return height + slope.x * off.x + slope.y * off.y;
  }
};

Vector2 Middle(const Terrain& terrain, int q, int r) {
  const float across = kApart * std::numbers::sqrt3_v<float>;
  const auto [x, z] = terrain.InWorld(
      {.x = across * (static_cast<float>(q) + 0.5f * static_cast<float>(r)),
       .z = 1.5f * kApart * static_cast<float>(r)});
  return {x, z};
}

// Of a column, from the middle.
std::array<Vector2, 6> Corners(float reach) {
  std::array<Vector2, 6> corners;
  for (int k = 0; k < 6; ++k) {
    const float turn = kTurn * (static_cast<float>(k) - 0.5f) / 6.0f;
    corners[k] = {reach * std::cos(turn), reach * std::sin(turn)};
  }
  return corners;
}

Column Grown(const Terrain& terrain, const world::Canyons& canyons, Vector2 at,
             float out, uint32_t roll) {
  const float lean = kTurn * Roll(roll, 0, 1);
  const float steep = 0.5f * Roll(roll, 0, 2);
  Column column{.out = out,
                .slope = {steep * std::cos(lean), steep * std::sin(lean)}};
  if (out < kFront) {
    column.height = canyons.floor() + 0.2f + 1.3f * Roll(roll, 0, 3);
    return column;
  }
  const float ground = std::max(terrain.Height(at.x, at.y), canyons.top());
  const auto [x, z] = terrain.Local(at.x, at.y);
  const float steps = 1.6f * Noise(terrain.seed() + 5330, x / 5.0f, z / 5.0f);
  // The first row is lower, and few stand out against the sky.
  const float back = std::min(out / 3.0f, 1.0f);
  const float spire = Roll(roll, 0, 4) < 0.05f ? 4.0f * Roll(roll, 0, 5) : 0.0f;
  column.height = ground - 3.2f * (1.0f - back) + steps +
                  2.4f * (Roll(roll, 0, 3) - 0.35f) + spire;
  return column;
}

Color Glassy(Color color, float shade) {
  Color glass = Shade(color, shade);
  glass.a = kGlass;
  return glass;
}

// Meters between what is built and the middles of the columns and plates.
constexpr float kRoom = 1.2f;

// Whether a platform or a fort stands in place of columns and plates.
bool BuiltOver(const world::Canyons& canyons, Vector2 at) {
  return std::ranges::any_of(
      canyons.courts(), [&](const world::Canyons::Court& court) {
        const bool on_dais =
            court.has_dais() && Vector2Distance(at, {court.x(), court.z()}) <
                                    DaisOf(court).reach() + kRoom;
        return on_dais ||
               (court.has_fort() &&
                FromMasonry(FortOf(court), {.x = at.x, .z = at.y}) < kRoom);
      });
}

}  // namespace

std::vector<CanyonPiece> CanyonColumns(const Terrain& terrain,
                                       const world::Canyons& canyons) {
  std::map<std::pair<int, int>, Column> columns;
  const float across = kApart * std::numbers::sqrt3_v<float>;
  const int rows = static_cast<int>(terrain.half_size() / (1.5f * kApart));
  const int wide = static_cast<int>(terrain.half_size() / across);
  for (int r = -rows; r <= rows; ++r) {
    for (int k = -wide; k <= wide; ++k) {
      const int q = k - r / 2;
      const Vector2 at = Middle(terrain, q, r);
      const float out = terrain.FromCanyons(at.x, at.y);
      const uint32_t roll = Hash(terrain.seed() + 5340, q, r);
      const bool stub = out < kFront;
      if (out < kStubs || out > kDeep || (stub && Roll(roll, 0, 0) > 0.4f) ||
          BuiltOver(canyons, at)) {
        continue;
      }
      columns.try_emplace({q, r}, Grown(terrain, canyons, at, out, roll));
    }
  }
  std::vector<CanyonPiece> pieces;
  pieces.reserve(columns.size());
  const Color sides = ColorOf(canyons.sides());
  const Color tops = ColorOf(canyons.tops());
  const std::array<Vector2, 6> corners = Corners(kColumn);
  for (const auto& [cell, column] : columns) {
    const auto [q, r] = cell;
    const Vector2 middle = Middle(terrain, q, r);
    const uint32_t roll = Hash(terrain.seed() + 5350, q, r);
    CanyonPiece& piece = pieces.emplace_back(
        CanyonPiece{.at = {middle.x, canyons.floor(), middle.y}});
    std::array<Vector3, 6> ring;
    for (int k = 0; k < 6; ++k) {
      ring[k] = {middle.x + corners[k].x, column.At(corners[k]),
                 middle.y + corners[k].y};
    }
    const float shade = 0.8f + 0.4f * Roll(roll, 0, 0);
    const int glint = static_cast<int>(12.0f * Roll(roll, 0, 1));
    for (int k = 0; k < 6; ++k) {
      const auto next =
          columns.find({q + kNeighbours[k].first, r + kNeighbours[k].second});
      const float low = next == columns.end() || column.out < kWhole
                            ? canyons.floor() - 0.6f
                            : next->second.height - kGap;
      const Vector3 a = ring[k];
      const Vector3 b = ring[(k + 1) % 6];
      if (low >= std::min(a.y, b.y)) {
        continue;
      }
      const Vector3 c{b.x, low, b.z};
      const Vector3 d{a.x, low, a.z};
      const Vector3 within{middle.x, (low + column.height) / 2.0f, middle.y};
      const Color side = k == glint
                             ? Glassy(tops, shade)
                             : Glassy(sides, shade * (0.88f + 0.05f * (k % 4)));
      AddFacing(piece.faces, a, b, c, within, side);
      AddFacing(piece.faces, a, c, d, within, side);
    }
    const Vector3 inside{middle.x, column.height - 2.0f, middle.y};
    for (int k = 1; k + 1 < 6; ++k) {
      AddFacing(piece.faces, ring[0], ring[k], ring[k + 1], inside,
                Glassy(tops, shade));
    }
  }
  return pieces;
}

std::vector<CanyonPiece> CanyonPlates(const Terrain& terrain,
                                      const world::Canyons& canyons) {
  // Meters from the walls.
  constexpr float kClosed = 1.5f;
  constexpr float kThin = 8.0f;
  // The share of them in the middle.
  constexpr float kLeft = 0.3f;
  constexpr float kPlate = 1.02f;
  constexpr float kOver = 0.03f;
  const std::array<Vector2, 6> corners = Corners(kPlate);
  const Color sides = ColorOf(canyons.sides());
  const Color tops = ColorOf(canyons.tops());
  const float across = kApart * std::numbers::sqrt3_v<float>;
  const int rows = static_cast<int>(terrain.half_size() / (1.5f * kApart));
  const int wide = static_cast<int>(terrain.half_size() / across);
  const auto drawn = [&terrain](float x, float z) {
    return UnderColumns(terrain, x, z, terrain.Height(x, z));
  };
  std::vector<CanyonPiece> plates;
  for (int r = -rows; r <= rows; ++r) {
    for (int k = -wide; k <= wide; ++k) {
      const int q = k - r / 2;
      const Vector2 at = Middle(terrain, q, r);
      const float away = -terrain.FromCanyons(at.x, at.y);
      const uint32_t roll = Hash(terrain.seed() + 5360, q, r);
      const float thinned =
          std::clamp((away - kClosed) / (kThin - kClosed), 0.0f, 1.0f);
      if (away < 0.0f || Roll(roll, 0, 0) > std::lerp(1.0f, kLeft, thinned) ||
          BuiltOver(canyons, at)) {
        continue;
      }
      CanyonPiece& plate =
          plates.emplace_back(CanyonPiece{.at = {at.x, canyons.floor(), at.y}});
      // As level as the ground under it.
      const float middle = drawn(at.x, at.y);
      std::array<float, 6> rises;
      Vector2 slope{};
      for (int corner = 0; corner < 6; ++corner) {
        const Vector2 out = corners[corner];
        rises[corner] = drawn(at.x + out.x, at.y + out.y) - middle;
        slope = Vector2Add(
            slope, Vector2Scale(out, rises[corner] / (3.0f * kPlate * kPlate)));
      }
      float lift = 0.0f;
      for (int corner = 0; corner < 6; ++corner) {
        lift = std::max(
            lift, rises[corner] - Vector2DotProduct(slope, corners[corner]));
      }
      std::array<Vector3, 6> ring;
      for (int corner = 0; corner < 6; ++corner) {
        const Vector2 out = corners[corner];
        ring[corner] = {at.x + out.x,
                        middle + Vector2DotProduct(slope, out) + lift + kOver,
                        at.y + out.y};
      }
      const Color color =
          Glassy(ColorLerp(sides, tops, 0.7f * Roll(roll, 0, 1)),
                 0.85f + 0.3f * Roll(roll, 0, 2));
      const Vector3 inside{at.x, middle - 1.0f, at.y};
      for (int corner = 1; corner + 1 < 6; ++corner) {
        AddFacing(plate.faces, ring[0], ring[corner], ring[corner + 1], inside,
                  color);
      }
    }
  }
  return plates;
}

float UnderColumns(const Terrain& terrain, float x, float z, float height) {
  // Meters into the rock. The slope begins in front of the columns, and shows
  // in a notch between two of them unless it's behind the second row.
  constexpr float kSlope = -1.0f;
  constexpr float kHides = 5.0f;
  // Of a yard and the front wall of the fort, under the bed of their cobbles.
  constexpr float kPaved = 3.5f;
  constexpr float kUnderBed = 0.12f;
  const Canyons& canyons = terrain.shape().canyons;
  if (std::ranges::any_of(canyons.courts, [&](const Canyons::Court& court) {
        return court.yard && court.yard->Away({.x = x, .z = z}) < kPaved;
      })) {
    return canyons.floor - kUnderBed;
  }
  const float out = terrain.FromCanyons(x, z);
  return out > kSlope && out < kHides ? std::min(height, canyons.floor)
                                      : height;
}

Color BesideColumns(const Terrain& terrain, const world::Canyons& canyons,
                    float x, float z, Color ground) {
  if (terrain.FromCanyons(x, z) <= 0.0f) {
    return ground;
  }
  Color rock =
      ColorLerp(ColorOf(canyons.sides()), ColorOf(canyons.tops()), 0.5f);
  rock.a = ground.a;
  return rock;
}

}  // namespace nanommo
