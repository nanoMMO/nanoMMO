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

constexpr int kTurns = 120;
constexpr int kRings = 44;

// The steps to a column's neighbors, in the order of its sides.
constexpr std::array<std::pair<int, int>, 6> kNeighbours = {
    {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}}};

Vector2 Middle(int q, int r) {
  const float across = kApart * std::numbers::sqrt3_v<float>;
  return {across * (static_cast<float>(q) + 0.5f * static_cast<float>(r)),
          1.5f * kApart * static_cast<float>(r)};
}

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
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

float Volcano::Height(float turn, float out) const {
  const float x = std::cos(turn);
  const float z = std::sin(turn);
  const float share = std::clamp(1.0f - out / radius, 0.0f, 1.0f);
  // Gullies that widen on the way down, read on a circle, which joins up.
  const float gully =
      std::abs(Fractal(seed, 5.0f * x + 20.0f, 5.0f * z + 20.0f, 3));
  const float rough = Fractal(seed + 1, out * x / 11.0f, out * z / 11.0f, 3);
  const float sides = Smooth(share / 0.15f) * Smooth((1.0f - share) / 0.3f);
  // Shoulders, which keep it from being a plain cone.
  const float bulk = Fractal(seed + 3, 1.3f * x + 9.0f, 1.3f * z + 9.0f, 2);
  float tall = height * std::pow(share, 1.75f + 0.35f * bulk) +
               sides * (17.0f * (gully - 0.3f) + 7.0f * rough);
  const float lip =
      1.0f + 0.3f * Fractal(seed + 2, 1.6f * x + 5.0f, 1.6f * z + 5.0f, 2);
  if (out < crater * lip) {
    const float in = 1.0f - out / (crater * lip);
    tall -= 16.0f * Smooth(1.6f * in);
  }
  return tall - 2.0f;
}

std::vector<Face> VolcanoSlopes(const Volcano& volcano, Color rock, Color ash) {
  std::vector<Face> faces;
  const auto at = [&](int turn, int ring) {
    // Closer together near the top, where the outline shows.
    const float share = static_cast<float>(ring) / kRings;
    const float out = volcano.radius * std::pow(share, 1.35f);
    const float way = kTurn * static_cast<float>(turn % kTurns) / kTurns;
    return Vector3{volcano.x + out * std::cos(way), volcano.Height(way, out),
                   volcano.z + out * std::sin(way)};
  };
  for (int ring = 0; ring < kRings; ++ring) {
    for (int turn = 0; turn < kTurns; ++turn) {
      const Vector3 a = at(turn, ring);
      const Vector3 b = at(turn + 1, ring);
      const Vector3 c = at(turn + 1, ring + 1);
      const Vector3 d = at(turn, ring + 1);
      const Vector3 under{volcano.x, -volcano.height, volcano.z};
      const float grain = Roll(volcano.seed, ring * kTurns + turn, 5);
      const Color color =
          Shade(ColorLerp(rock, ash, grain * grain), 0.85f + 0.3f * grain);
      if (ring > 0) {
        AddFacing(faces, a, b, c, under, color);
      }
      AddFacing(faces, a, c, d, under, color);
    }
  }
  return faces;
}

std::vector<RunCorner> LavaRuns(const Volcano& volcano, int runs) {
  constexpr float kStep = 1.6f;
  // In meters over the slope, which the ribbon would cut into.
  constexpr float kOver = 0.5f;
  std::vector<RunCorner> corners;
  for (int run = 0; run < runs; ++run) {
    const auto roll = [&](int die) { return Roll(volcano.seed + 9, run, die); };
    float turn = kTurn * (static_cast<float>(run) + 0.7f * roll(0)) /
                 static_cast<float>(runs);
    const float reach = volcano.radius * (0.3f + 0.6f * roll(1));
    const float wide = 0.9f + 1.5f * roll(2);
    const float start = volcano.crater * 0.8f;
    std::array<Vector3, 2> last{};
    float down = 0.0f;
    float last_heat = 1.0f;
    for (float out = start; out < reach; out += kStep) {
      // Down whichever way is lower, as lava goes.
      const float feel = 2.5f / out;
      const float left = volcano.Height(turn - feel, out + kStep);
      const float right = volcano.Height(turn + feel, out + kStep);
      turn += std::clamp((left - right) * 0.12f, -1.0f, 1.0f) * feel;
      const float share = (out - start) / (reach - start);
      const float heat = 1.0f - share;
      const float half =
          wide * (0.5f + 0.9f * std::sqrt(share)) * std::sqrt(heat) + 0.05f;
      std::array<Vector3, 2> now;
      for (int side = 0; side < 2; ++side) {
        const float way = turn + (side == 0 ? -half : half) / out;
        now[side] = {
            volcano.x + out * std::cos(way),
            std::max(volcano.Height(way, out), volcano.Height(turn, out)) +
                kOver,
            volcano.z + out * std::sin(way)};
      }
      if (out > start) {
        const RunCorner a{last[0], -1.0f, down, last_heat};
        const RunCorner b{last[1], 1.0f, down, last_heat};
        const RunCorner c{now[1], 1.0f, down + kStep, heat};
        const RunCorner d{now[0], -1.0f, down + kStep, heat};
        corners.insert(corners.end(), {a, b, c, a, c, d});
        down += kStep;
      }
      last = now;
      last_heat = heat;
    }
  }
  return corners;
}

}  // namespace nanommo
