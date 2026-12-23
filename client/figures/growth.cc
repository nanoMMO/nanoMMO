#include "client/figures/growth.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

Vector2 Toward(float turn, float distance) {
  return {distance * std::sin(turn), distance * std::cos(turn)};
}

// Any two ways across it.
Vector3 Across(Vector3 way) {
  const Vector3 other = std::abs(way.y) < 0.9f ? Vector3{0.0f, 1.0f, 0.0f}
                                               : Vector3{1.0f, 0.0f, 0.0f};
  return Vector3Normalize(Vector3CrossProduct(way, other));
}

void Fork(Dice& dice, Vector3 from, Vector3 to, float wide, float starts,
          int depth, std::vector<Bough>& boughs) {
  constexpr int kDeepest = 2;
  const Vector3 whole = Vector3Subtract(to, from);
  const float length = Vector3Length(whole);
  const Vector3 way = Vector3Normalize(whole);
  const Vector3 across = Across(way);
  const Vector3 other = Vector3CrossProduct(way, across);
  // In meters. A short bolt has finer turns.
  const float stretch = std::clamp(length / 14.0f, 0.2f, 0.5f);
  const int steps = std::max(static_cast<int>(length / stretch), 3);
  Vector3 at = from;
  for (int i = 1; i <= steps; ++i) {
    const float along = static_cast<float>(i) / static_cast<float>(steps);
    const float free = depth == 0 ? std::sqrt(4.0f * along * (1.0f - along))
                                  : std::min(1.0f, 2.0f * along);
    const float stray = (depth == 0 ? 0.8f : 0.6f) * stretch * free;
    const Vector3 next = Vector3Add(
        Vector3Add(from, Vector3Scale(whole, along)),
        Vector3Add(Vector3Scale(across, stray * dice.Between(-1.0f, 1.0f)),
                   Vector3Scale(other, stray * dice.Between(-1.0f, 1.0f))));
    const float share = 0.5f / static_cast<float>(depth + 1);
    const float before = static_cast<float>(i - 1) / static_cast<float>(steps);
    boughs.push_back({.from = at,
                      .to = next,
                      .wide = wide * (depth == 0 ? 1.0f : 1.0f - 0.8f * along),
                      .starts = std::min(starts + share * before * 2.0f, 1.0f),
                      .ends = std::min(starts + share * along * 2.0f, 1.0f),
                      .depth = depth});
    if (depth < kDeepest && i > 1 && i < steps &&
        dice.Throw() < (depth == 0 ? 0.42f : 0.2f)) {
      const float turn = dice.Between(0.0f, 2.0f * PI);
      const float lean = dice.Between(0.6f, 1.5f);
      const Vector3 aside = Vector3Add(Vector3Scale(across, std::cos(turn)),
                                       Vector3Scale(other, std::sin(turn)));
      const float reach = std::sqrt(1.0f - along) * length *
                          dice.Between(0.18f, depth == 0 ? 0.48f : 0.5f);
      const Vector3 end =
          Vector3Add(next, Vector3Scale(Vector3Normalize(Vector3Add(
                                            way, Vector3Scale(aside, lean))),
                                        std::max(reach, 0.8f)));
      Fork(dice, next, end, 0.5f * wide,
           std::min(starts + share * along * 2.0f, 1.0f), depth + 1, boughs);
    }
    at = next;
  }
}

void Creep(Dice& dice, Vector2 from, float turn, float wide, float starts,
           float reach, int depth, std::vector<Twig>& twigs) {
  constexpr int kDeepest = 3;
  Vector2 at = from;
  const float step = reach / 9.0f;
  while (true) {
    turn += dice.Between(-0.55f, 0.55f);
    const Vector2 next =
        Vector2Add(at, Toward(turn, step * dice.Between(0.7f, 1.3f)));
    const float far = Vector2Length(next) / reach;
    if (far > 1.0f || wide < 0.06f) {
      return;
    }
    const float thinner = wide * 0.84f;
    twigs.push_back({.from = at,
                     .to = next,
                     .wide_from = wide,
                     .wide_to = thinner,
                     .starts = starts,
                     .ends = std::max(far, starts),
                     .depth = depth});
    if (depth < kDeepest && dice.Throw() < 0.5f) {
      const float side = dice.Throw() < 0.5f ? -1.0f : 1.0f;
      Creep(dice, next, turn + side * dice.Between(0.5f, 1.0f), 0.6f * thinner,
            std::max(far, starts), reach, depth + 1, twigs);
    }
    wide = thinner;
    starts = std::max(far, starts);
    at = next;
  }
}

}  // namespace

float Dice::Throw() {
  uint32_t h = seed_ * 0x9E3779B1u ^ ++thrown_ * 0x85EBCA77u;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  h ^= h >> 12;
  h *= 0x297A2D39u;
  h ^= h >> 15;
  return static_cast<float>(h >> 8) / 16777216.0f;
}

std::vector<Twig> GrowSnowflake(uint32_t seed, float reach) {
  constexpr int kArms = 6;
  constexpr float kSixth = PI / 3.0f;
  Dice dice(seed);
  // One arm along y, from which the rest are turned and mirrored.
  std::vector<Twig> arm;
  const int branches = 3 + static_cast<int>(2.99f * dice.Throw());
  float from = 0.0f;
  const auto wide = [](float along) { return 1.0f - 0.75f * along; };
  std::vector<float> joints;
  joints.reserve(branches + 1);
  for (int i = 0; i < branches; ++i) {
    joints.push_back((static_cast<float>(i) + dice.Between(0.75f, 1.2f)) /
                     (static_cast<float>(branches) + 0.6f));
  }
  joints.push_back(1.0f);
  for (std::size_t i = 0; i < joints.size(); ++i) {
    const float joint = std::min(joints[i], 1.0f);
    arm.push_back({.from = {0.0f, from * reach},
                   .to = {0.0f, joint * reach},
                   .wide_from = wide(from),
                   .wide_to = i + 1 == joints.size() ? 0.0f : wide(joint),
                   .starts = from,
                   .ends = joint,
                   .depth = 0});
    if (i + 1 < joints.size()) {
      const float length = reach *
                           std::min(0.62f * (1.02f - joint), 0.5f * joint) *
                           dice.Between(0.65f, 1.0f);
      const Vector2 root{0.0f, joint * reach};
      const Vector2 way = Toward(kSixth, 1.0f);
      const float grown = length / reach;
      arm.push_back({.from = root,
                     .to = Vector2Add(root, Vector2Scale(way, length)),
                     .wide_from = 0.7f * wide(joint),
                     .wide_to = 0.0f,
                     .starts = joint,
                     .ends = std::min(joint + grown, 1.0f),
                     .depth = 1});
      const float share = dice.Between(0.4f, 0.65f);
      const Vector2 fork = Vector2Add(root, Vector2Scale(way, share * length));
      for (const float turn : {0.0f, 2.0f * kSixth}) {
        const float twig = 0.36f * length * dice.Between(0.7f, 1.0f);
        arm.push_back({.from = fork,
                       .to = Vector2Add(fork, Toward(turn, twig)),
                       .wide_from = 0.4f * wide(joint),
                       .wide_to = 0.0f,
                       .starts = std::min(joint + share * grown, 1.0f),
                       .ends = std::min(joint + grown, 1.0f),
                       .depth = 2});
      }
    }
    from = joint;
  }
  const float turned = dice.Between(0.0f, kSixth);
  std::vector<Twig> flake;
  for (int k = 0; k < kArms; ++k) {
    const float turn = turned + kSixth * static_cast<float>(k);
    for (const float side : {1.0f, -1.0f}) {
      for (const Twig& twig : arm) {
        if (twig.depth == 0 && side < 0.0f) {
          continue;
        }
        const auto place = [&](Vector2 at) {
          const float x = side * at.x;
          return Vector2{x * std::cos(turn) + at.y * std::sin(turn),
                         at.y * std::cos(turn) - x * std::sin(turn)};
        };
        Twig placed = twig;
        placed.from = place(twig.from);
        placed.to = place(twig.to);
        flake.push_back(placed);
      }
    }
  }
  return flake;
}

std::vector<Twig> GrowRoots(uint32_t seed, float reach) {
  Dice dice(seed);
  std::vector<Twig> roots;
  const int count = 6 + static_cast<int>(2.99f * dice.Throw());
  for (int i = 0; i < count; ++i) {
    const float turn = 2.0f * PI *
                       (static_cast<float>(i) + dice.Between(-0.3f, 0.3f)) /
                       static_cast<float>(count);
    Creep(dice, {0.0f, 0.0f}, turn, dice.Between(0.7f, 1.0f), 0.0f,
          reach * dice.Between(0.7f, 1.0f), 0, roots);
  }
  return roots;
}

std::vector<Bough> GrowLightning(uint32_t seed, Vector3 from, Vector3 to) {
  Dice dice(seed);
  std::vector<Bough> boughs;
  Fork(dice, from, to, 1.0f, 0.0f, 0, boughs);
  return boughs;
}

Fracture Crack(uint32_t seed, int spokes, float reach) {
  constexpr std::array<float, Fracture::kRings> kOut = {0.2f, 0.45f, 0.73f,
                                                        1.0f};
  Dice dice(seed);
  Fracture fracture{.spokes = std::max(spokes, 3), .points = {}};
  const float slice = 2.0f * PI / static_cast<float>(fracture.spokes);
  const float turned = dice.Between(0.0f, slice);
  for (int i = 0; i < fracture.spokes; ++i) {
    float turn =
        turned + slice * (static_cast<float>(i) + dice.Between(-0.24f, 0.24f));
    const float longer = dice.Between(0.8f, 1.0f);
    for (const float out : kOut) {
      turn += 0.16f * slice * dice.Between(-1.0f, 1.0f);
      fracture.points.push_back(
          Toward(turn, reach * longer * out * dice.Between(0.9f, 1.0f)));
    }
  }
  return fracture;
}

std::vector<Vector2> StarPolygon(int points, int step) {
  std::vector<Vector2> corners;
  if (points < 3 || step < 1) {
    return corners;
  }
  // Without a common divisor, one line goes through all the corners.
  const int around = points / std::gcd(points, step);
  for (int i = 0; i <= around; ++i) {
    corners.push_back(Toward(2.0f * PI * static_cast<float>(i * step % points) /
                                 static_cast<float>(points),
                             1.0f));
  }
  return corners;
}

}  // namespace nanommo
