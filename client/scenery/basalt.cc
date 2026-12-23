#include "client/scenery/basalt.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/scenery/shapes.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// In meters, from a column's middle to its corners, and to its neighbor's.
constexpr float kColumn = 0.62f;
constexpr float kApart = 0.66f;
constexpr float kFoot = -3.0f;
// How far down a gap between two columns shows.
constexpr float kGap = 0.5f;

// The steps to a column's neighbors, in the order of its sides.
constexpr std::array<std::pair<int, int>, 6> kNeighbours = {
    {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}}};

Vector2 Middle(int q, int r) {
  const float across = kApart * std::numbers::sqrt3_v<float>;
  return {across * (static_cast<float>(q) + 0.5f * static_cast<float>(r)),
          1.5f * kApart * static_cast<float>(r)};
}

}  // namespace

std::vector<Face> BasaltColumns(const std::vector<Stack>& stacks, Color sides,
                                Color tops, uint32_t seed) {
  std::map<std::pair<int, int>, float> columns;
  for (const Stack& stack : stacks) {
    const float across = kApart * std::numbers::sqrt3_v<float>;
    const int rows = static_cast<int>(stack.radius / (1.5f * kApart)) + 1;
    const int middle = static_cast<int>(std::round(stack.z / (1.5f * kApart)));
    for (int r = middle - rows; r <= middle + rows; ++r) {
      const float start = stack.x / across - 0.5f * static_cast<float>(r);
      const int wide = static_cast<int>(stack.radius / across) + 1;
      const int near = static_cast<int>(std::round(start));
      for (int q = near - wide; q <= near + wide; ++q) {
        const Vector2 at = Middle(q, r);
        const float edge = 1.0f + 0.35f * Noise(seed, at.x / 2.7f, at.y / 2.7f);
        const float out =
            std::hypot(at.x - stack.x, at.y - stack.z) / (stack.radius * edge);
        if (out >= 1.0f) {
          continue;
        }
        const float share = std::pow(1.0f - out * out, stack.falls);
        const float roll = Roll(seed, q * 131 + r, 3);
        const float tall =
            stack.height * share * (1.0f + 0.4f * stack.rough * (roll - 0.7f)) +
            stack.rough * (roll - 0.4f);
        float& height = columns.try_emplace({q, r}, kFoot).first->second;
        height = std::max(height, tall);
      }
    }
  }
  std::vector<Face> faces;
  for (const auto& [cell, height] : columns) {
    const auto [q, r] = cell;
    const Vector2 middle = Middle(q, r);
    std::array<Vector3, 6> ring;
    for (int k = 0; k < 6; ++k) {
      const float turn = kTurn * (static_cast<float>(k) - 0.5f) / 6.0f;
      ring[k] = {middle.x + kColumn * std::cos(turn), height,
                 middle.y + kColumn * std::sin(turn)};
    }
    const Color side = Stone(sides, seed, q * 131 + r);
    const Color top = Stone(tops, seed + 1, q * 131 + r);
    const Vector3 inside{middle.x, height - 1.0f, middle.y};
    for (int k = 0; k < 6; ++k) {
      const Vector3 a = ring[k];
      const Vector3 b = ring[(k + 1) % 6];
      const auto next =
          columns.find({q + kNeighbours[k].first, r + kNeighbours[k].second});
      const float low =
          next == columns.end() ? kFoot : std::max(next->second, kFoot) - kGap;
      if (low < height) {
        const Vector3 c{b.x, low, b.z};
        const Vector3 d{a.x, low, a.z};
        const Vector3 within{middle.x, (low + height) / 2.0f, middle.y};
        AddFacing(faces, a, b, c, within, side);
        AddFacing(faces, a, c, d, within, side);
      }
    }
    for (int k = 1; k + 1 < 6; ++k) {
      AddFacing(faces, ring[0], ring[k], ring[k + 1], inside, top);
    }
  }
  return faces;
}

}  // namespace nanommo
