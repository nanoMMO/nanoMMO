#include "common/terrain/rock_shape.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

Point Sum(Point a, Point b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }

Point Scaled(Point a, float by) { return {a.x * by, a.y * by, a.z * by}; }

float Dot(Point a, Point b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Point Unit(Point a) { return Scaled(a, 1.0f / std::sqrt(Dot(a, a))); }

float Mix(float a, float b, float share) { return a + (b - a) * share; }

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

float Lattice(uint32_t seed, int32_t x, int32_t y, int32_t z) {
  return static_cast<float>(Hash(Hash(seed, x, y), z, 0) >> 8) *
             (2.0f / 16777215.0f) -
         1.0f;
}

// Of radius 1, with triangles anticlockwise from outside.
void Icosphere(int levels, RockShape& ball) {
  constexpr float kPhi = std::numbers::phi_v<float>;
  for (const Point& corner : std::array<Point, 12>{{
           {-1.0f, kPhi, 0.0f},
           {1.0f, kPhi, 0.0f},
           {-1.0f, -kPhi, 0.0f},
           {1.0f, -kPhi, 0.0f},
           {0.0f, -1.0f, kPhi},
           {0.0f, 1.0f, kPhi},
           {0.0f, -1.0f, -kPhi},
           {0.0f, 1.0f, -kPhi},
           {kPhi, 0.0f, -1.0f},
           {kPhi, 0.0f, 1.0f},
           {-kPhi, 0.0f, -1.0f},
           {-kPhi, 0.0f, 1.0f},
       }}) {
    ball.corners.push_back(Unit(corner));
  }
  ball.faces = {
      {0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
      {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
      {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
      {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1},
  };
  for (int level = 0; level < levels; ++level) {
    std::map<std::pair<int, int>, int> middles;
    const auto middle = [&](int a, int b) {
      const std::pair<int, int> edge = std::minmax(a, b);
      const auto found = middles.find(edge);
      if (found != middles.end()) {
        return found->second;
      }
      const Point& from = ball.corners[a];
      const Point& to = ball.corners[b];
      ball.corners.push_back(
          Unit({Mix(from.x, to.x, 0.5f), Mix(from.y, to.y, 0.5f),
                Mix(from.z, to.z, 0.5f)}));
      const int added = static_cast<int>(ball.corners.size()) - 1;
      middles.emplace(edge, added);
      return added;
    };
    std::vector<std::array<int, 3>> split;
    for (const auto& [a, b, c] : ball.faces) {
      const int ab = middle(a, b);
      const int bc = middle(b, c);
      const int ca = middle(c, a);
      split.push_back({a, ab, ca});
      split.push_back({b, bc, ab});
      split.push_back({c, ca, bc});
      split.push_back({ab, bc, ca});
    }
    ball.faces = std::move(split);
  }
}

}  // namespace

float RockDice::Between(float low, float high) {
  const uint32_t hash = Hash(seed_, next_++, 7);
  return low + (high - low) * static_cast<float>(hash >> 8) / 16777216.0f;
}

float Noise3(uint32_t seed, Point at) {
  const Point low{std::floor(at.x), std::floor(at.y), std::floor(at.z)};
  const auto x = static_cast<int32_t>(low.x);
  const auto y = static_cast<int32_t>(low.y);
  const auto z = static_cast<int32_t>(low.z);
  const float u = Smooth(at.x - low.x);
  const float v = Smooth(at.y - low.y);
  const float w = Smooth(at.z - low.z);
  const auto along = [&](int32_t up, int32_t back) {
    return Mix(Lattice(seed, x, y + up, z + back),
               Lattice(seed, x + 1, y + up, z + back), u);
  };
  return Mix(Mix(along(0, 0), along(1, 0), v), Mix(along(0, 1), along(1, 1), v),
             w);
}

RockShape ShapeOfRock(uint32_t seed, float metres, RockDice& dice) {
  const bool boulder = metres >= kBoulderSize;
  RockShape rock;
  Icosphere(boulder ? 2 : 1, rock);

  // One statement per number, since the order of the dice makes the shape.
  Point offset;
  offset.x = dice.Between(0.0f, 64.0f);
  offset.y = dice.Between(0.0f, 64.0f);
  offset.z = dice.Between(0.0f, 64.0f);
  const float lumpy = dice.Between(0.18f, 0.3f);
  for (Point& corner : rock.corners) {
    const Point at = Sum(Scaled(corner, 1.1f), offset);
    const float bump = lumpy * Noise3(seed, at) +
                       0.35f * lumpy * Noise3(seed + 1, Scaled(at, 2.6f));
    corner = Scaled(corner, 1.0f + bump);
  }

  const int cuts = 4 + static_cast<int>(dice.Between(0.0f, 3.99f));
  std::vector<std::pair<Point, float>> planes;
  for (int cut = 0; cut < cuts; ++cut) {
    const float around = dice.Between(0.0f, kTurn);
    const float rise =
        cut == 0 ? dice.Between(0.75f, 1.0f) : dice.Between(-0.3f, 0.6f);
    const float level = std::sqrt(1.0f - rise * rise);
    const Point out{level * std::cos(around), rise, level * std::sin(around)};
    const float depth =
        cut == 0 ? dice.Between(0.45f, 0.65f) : dice.Between(0.5f, 0.78f);
    for (Point& corner : rock.corners) {
      const float past = Dot(corner, out) - depth;
      if (past > 0.0f) {
        corner = Sum(corner, Scaled(out, -past));
      }
    }
    planes.push_back({out, depth});
  }
  rock.cuts.assign(rock.corners.size(), 0);
  for (std::size_t k = 0; k < rock.corners.size(); ++k) {
    for (std::size_t cut = 0; cut < planes.size(); ++cut) {
      const auto& [out, depth] = planes[cut];
      if (std::abs(Dot(rock.corners[k], out) - depth) < 1e-4f) {
        rock.cuts[k] |= 1u << cut;
      }
    }
  }
  for (std::size_t cut = 0; cut < planes.size(); ++cut) {
    rock.shades.push_back(dice.Between(0.84f, 1.14f));
  }

  const float tall =
      boulder ? dice.Between(0.55f, 0.8f) : dice.Between(0.45f, 0.7f);
  const float wide = dice.Between(0.75f, 0.95f);
  const float lean = dice.Between(-0.12f, 0.12f);
  const float cosine = std::cos(lean);
  const float sine = std::sin(lean);
  const auto leant = [=](Point at) {
    const float y = at.y * tall;
    return Point{at.x * cosine - y * sine, at.x * sine + y * cosine,
                 at.z * wide};
  };
  constexpr float kFlatFoot = -0.6f;
  float reach = 0.0f;
  float lowest = std::numeric_limits<float>::max();
  float highest = std::numeric_limits<float>::lowest();
  for (Point& corner : rock.corners) {
    corner.y = std::max(corner.y, kFlatFoot);
    corner = leant(corner);
    reach =
        std::max(reach, std::sqrt(corner.x * corner.x + corner.z * corner.z));
    lowest = std::min(lowest, corner.y);
    highest = std::max(highest, corner.y);
  }
  const float scale = metres / (2.0f * reach);
  rock.height = (highest - lowest) * scale;
  const float lift = -kRockSunk * rock.height - lowest * scale;
  for (Point& corner : rock.corners) {
    corner = {corner.x * scale, corner.y * scale + lift, corner.z * scale};
  }

  // The first cut's plane, from its normal in the leant and scaled frame.
  const auto& [out, depth] = planes.front();
  const float up = out.y / tall;
  const Point normal{out.x * cosine - up * sine, out.x * sine + up * cosine,
                     out.z / wide};
  rock.top = {.height = depth / normal.y * scale + lift,
              .along_x = -normal.x / normal.y,
              .along_z = -normal.z / normal.y};
  return rock;
}

}  // namespace nanommo
