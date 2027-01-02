#include "client/scenery/roots.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/ground.h"
#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// The alpha world.frag reads as bark.
constexpr unsigned char kBark = 253;

// In girths, how deep the sides of a root go, which keeps them in the ground
// where it folds between two knots.
constexpr float kBuried = 0.2f;

// The highest that Overgrown in world.frag has the ground climb.
constexpr float kReach = 0.9f;

// In meters, how much higher the ground takes what's clear of it to be, on the
// trunk and on a root, which shows the bark of the back however low it lies.
constexpr float kBareTrunk = 0.14f;
constexpr float kBareRoot = 0.42f;

// In meters, the most of a root that stands up where players walk.
constexpr float kLow = 0.15f;

// The girth of a trunk that blends with the ground as high up as the shader has
// it.
constexpr float kUsualGirth = 0.5f;

float Smooth(float from, float to, float value) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float Between(uint32_t seed, int i, int die, float low, float high) {
  return std::lerp(low, high, Roll(seed, i, die));
}

Vector2 Way(float turn) { return {std::cos(turn), std::sin(turn)}; }

// How many times as far it is straight up from the steepest ground as straight
// out from it.
constexpr float kSteepest = 2.0f;

// The knot where a root may part in two.
constexpr std::size_t kForked = 2;

// In meters, under which a root is a ridge and not flat along the back.
constexpr float kRidge = 0.1f;

// The highest a root's back may be there.
float RoomAt(const Butt& butt, Vector2 at) {
  return kLow + 3.5f * std::max(0.0f, butt.solid + 0.25f - Vector2Length(at));
}

// How far straight up from the ground.
std::array<float, 3> FreeOf(const std::array<Vector3, 3>& corners,
                            const Soil& soil) {
  std::array<float, 3> free{};
  for (std::size_t k = 0; k < 3; ++k) {
    free[k] = corners[k].y - soil.HeightAt(corners[k].x, corners[k].z);
  }
  return free;
}

Root Fork(const Butt& butt, const Root& root, float heading, int k) {
  constexpr std::array<float, 5> kBacks = {0.85f, 0.7f, 0.42f, 0.2f, -0.4f};
  constexpr std::array<float, 5> kHalves = {0.72f, 0.58f, 0.4f, 0.22f, 0.04f};
  const Root::Knot& from = root.knots[kForked];
  const float side = Roll(butt.seed, k, 21) < 0.5f ? -1.0f : 1.0f;
  float turn = heading + side * Between(butt.seed, k, 22, 0.55f, 0.95f);
  Root fork{.fork = true};
  Vector2 at = from.at;
  for (std::size_t j = 0; j < kBacks.size(); ++j) {
    fork.knots.push_back(
        {.at = at,
         .back =
             std::min(std::max(from.back, 0.05f) * kBacks[j], RoomAt(butt, at)),
         .half = from.half * kHalves[j]});
    at = Vector2Add(at, Vector2Scale(Way(turn), 0.55f * butt.girth));
    turn -= side * Between(butt.seed, k, 23, 0.1f, 0.3f);
  }
  return fork;
}

}  // namespace

Butt BroadleafButt(uint32_t seed, float girth, float solid) {
  return {.seed = seed,
          .girth = girth,
          .flare = std::clamp(solid, 1.12f * girth, 1.42f * girth),
          .solid = solid,
          .roots = 4 + static_cast<int>(2.99f * Roll(seed, 0, 31)),
          .rise = Between(seed, 1, 31, 1.7f, 2.3f),
          .spread = Between(seed, 2, 31, 3.3f, 4.2f),
          .width = 0.5f,
          .forks = 0.6f};
}

Butt FirButt(uint32_t seed, float girth, float solid) {
  return {.seed = seed,
          .girth = girth,
          .flare = std::clamp(solid, 1.12f * girth, 1.35f * girth),
          .solid = solid,
          .roots = 5 + static_cast<int>(2.99f * Roll(seed, 0, 31)),
          .rise = Between(seed, 1, 31, 0.8f, 1.15f),
          .spread = Between(seed, 2, 31, 4.0f, 5.2f),
          .width = 0.3f,
          .forks = 0.35f};
}

float FlaredAt(const Butt& butt, float height) {
  return butt.girth +
         (butt.flare - butt.girth) *
             std::exp(-std::max(height, 0.0f) / (0.6f * butt.girth));
}

std::vector<Root> RootsOf(const Butt& butt) {
  // In girths, inside the trunk.
  constexpr float kStart = 0.75f;
  // Shares of the way from there to the root's end, of the rise and of the
  // width.
  constexpr std::array<float, 7> kOut = {0.0f,  0.17f, 0.33f, 0.52f,
                                         0.71f, 0.88f, 1.05f};
  constexpr std::array<float, 7> kBacks = {0.8f,  0.47f, 0.26f, 0.15f,
                                           0.09f, 0.04f, -0.05f};
  constexpr std::array<float, 7> kHalves = {0.95f, 0.82f, 0.6f, 0.43f,
                                            0.28f, 0.15f, 0.03f};
  std::vector<Root> roots;
  const float turned = kTurn * Roll(butt.seed, 0, 11);
  for (int k = 0; k < butt.roots; ++k) {
    const float size = Between(butt.seed, k, 12, 0.78f, 1.2f);
    float heading = turned + kTurn *
                                 (static_cast<float>(k) +
                                  Between(butt.seed, k, 13, -0.22f, 0.22f)) /
                                 static_cast<float>(butt.roots);
    const float curl = Between(butt.seed, k, 14, -0.32f, 0.32f);
    const float length = (butt.spread * size - kStart) * butt.girth;
    // Goes under for a stretch and comes up again.
    const bool dives = Roll(butt.seed, k, 15) < 0.3f;
    Root root;
    Vector2 at = Vector2Scale(Way(heading), kStart * butt.girth);
    float forked = heading;
    for (std::size_t j = 0; j < kOut.size(); ++j) {
      const int die = 16 * k + static_cast<int>(j);
      if (j > 0) {
        at = Vector2Add(
            at, Vector2Scale(Way(heading), (kOut[j] - kOut[j - 1]) * length));
        heading += curl + Between(butt.seed, die, 17, -0.2f, 0.2f);
      }
      const float uneven = Between(butt.seed, die, 16, 0.88f, 1.12f);
      float back = std::min(butt.rise * butt.girth * size * kBacks[j] * uneven,
                            RoomAt(butt, at));
      if (dives && j >= 3) {
        back = j == 3 ? -0.02f : 0.6f * back;
      }
      root.knots.push_back(
          {.at = at,
           .back = back,
           .half = butt.width * butt.girth * size * kHalves[j]});
      if (j == kForked) {
        forked = heading;
      }
    }
    if (Roll(butt.seed, k, 18) < butt.forks) {
      roots.push_back(Fork(butt, root, forked, k));
    }
    roots.push_back(std::move(root));
  }
  return roots;
}

void AddRoots(std::vector<Face>& faces, const Butt& butt, Color bark,
              Rind rind) {
  int nth = 0;
  for (const Root& root : RootsOf(butt)) {
    // From one side under the ground over the back to the other.
    std::vector<std::array<Vector3, 4>> rings;
    // The bark's lines go on from the trunk out.
    std::vector<float> alongs;
    const float grooves =
        0.75f * static_cast<float>(GroovesOf(root.knots.front().half));
    constexpr std::array<float, 4> kAcross = {0.0f, 0.36f, 0.64f, 1.0f};
    const auto grain = [&](std::size_t j, std::size_t s) {
      return BarkGrain(rind, grooves * kAcross[s], alongs[j]);
    };
    for (std::size_t j = 0; j < root.knots.size(); ++j) {
      const Root::Knot& knot = root.knots[j];
      alongs.push_back(
          j == 0
              ? 0.2f
              : alongs.back() + Vector2Distance(root.knots[j - 1].at, knot.at));
      const Vector2 along = Vector2Normalize(
          Vector2Subtract(root.knots[std::min(j + 1, root.knots.size() - 1)].at,
                          root.knots[j == 0 ? 0 : j - 1].at));
      const Vector2 side{-along.y, along.x};
      const float skew = knot.half * Between(butt.seed, ++nth, 19, -0.2f, 0.2f);
      const auto point = [&](float across, float height) {
        return Vector3{knot.at.x + side.x * across, height,
                       knot.at.y + side.y * across};
      };
      const float low = std::min(0.0f, knot.back) - kBuried * butt.girth;
      const float slant = Between(butt.seed, nth, 20, 0.86f, 1.0f);
      const float flat = knot.half < kRidge ? 0.0f : 0.5f * knot.half;
      rings.push_back(
          {point(-1.15f * knot.half, low),
           point(-flat + skew, knot.back * (flat > 0.0f ? slant : 1.0f)),
           point(flat + skew, knot.back), point(1.15f * knot.half, low)});
    }
    for (std::size_t j = 0; j + 1 < rings.size(); ++j) {
      const Vector3 inside = Vector3Lerp(
          Vector3Lerp(rings[j][0], rings[j][3], 0.5f),
          Vector3Lerp(rings[j + 1][0], rings[j + 1][3], 0.5f), 0.5f);
      const Vector3 under{inside.x, inside.y - 0.05f, inside.z};
      for (std::size_t s = 0; s < 3; ++s) {
        const Color color = Shade(bark, s == 1 ? 1.05f : 0.95f);
        const bool back = s == 1;
        if (!back || root.knots[j].half >= kRidge) {
          AddFacing(faces, rings[j][s], rings[j][s + 1], rings[j + 1][s + 1],
                    under, color,
                    {grain(j, s), grain(j, s + 1), grain(j + 1, s + 1)});
        }
        if (!back || root.knots[j + 1].half >= kRidge) {
          AddFacing(faces, rings[j][s], rings[j + 1][s + 1], rings[j + 1][s],
                    under, color,
                    {grain(j, s), grain(j + 1, s + 1), grain(j + 1, s)});
        }
      }
    }
  }
}

void LayDown(std::vector<Face>& faces, Vector3 at, const Butt& butt,
             const Terrain& terrain) {
  float most = 0.0f;
  for (int k = 0; k < 8; ++k) {
    const Vector2 out = Vector2Scale(Way(kTurn * static_cast<float>(k) / 8.0f),
                                     1.3f * butt.flare);
    most = std::max(
        most, std::abs(terrain.Height(at.x + out.x, at.z + out.y) - at.y));
  }
  // Over the backs of the roots.
  const float low = 1.2f * butt.girth;
  // Tall enough on a steep slope for what's higher to stay over what's lower.
  const float high = low + std::max(2.2f * butt.girth, 1.6f * most);
  const auto ground = [&](const Vector3& corner) {
    float height = terrain.Height(corner.x, corner.z);
    if (corner.y < at.y) {
      // As low as it gets nearby, for what's between two corners to stay under
      // a fold of the ground.
      const float near = 0.45f * butt.girth;
      for (const Vector2 way : {Vector2{near, 0.0f}, Vector2{-near, 0.0f},
                                Vector2{0.0f, near}, Vector2{0.0f, -near}}) {
        height = std::min(height,
                          terrain.Height(corner.x + way.x, corner.z + way.y));
      }
    }
    return height;
  };
  for (Face& face : faces) {
    if (face.color.a != kBark) {
      continue;
    }
    for (Vector3* corner : {&face.a, &face.b, &face.c}) {
      const float share =
          std::clamp((high - (corner->y - at.y)) / (high - low), 0.0f, 1.0f);
      if (share > 0.0f) {
        corner->y += share * (ground(*corner) - at.y);
      }
    }
  }
}

Bed::Bed(Vector3 at, const Butt& butt)
    : at_(at), seed_(butt.seed), inner_(0.8f * butt.flare) {
  for (int k = 0; k < kSides; ++k) {
    rims_.at(k) = butt.flare + butt.girth * Between(seed_, k, 41, 0.8f, 1.5f);
  }
  for (const Root& root : RootsOf(butt)) {
    if (root.fork) {
      continue;
    }
    const Vector2 end = root.knots[root.knots.size() - 2].at;
    const float turn = (std::atan2(end.y, end.x) - butt.yaw) / kTurn;
    const int k =
        static_cast<int>(std::lround((turn - std::floor(turn)) * kSides)) %
        kSides;
    rims_.at(k) = std::max(rims_.at(k), 1.05f * Vector2Length(end));
  }
}

float Bed::RimAt(float turn) const {
  const float place = (turn / kTurn + 1.0f) * kSides;
  const int k = static_cast<int>(place);
  return std::lerp(rims_.at(k % kSides), rims_.at((k + 1) % kSides),
                   place - static_cast<float>(k));
}

float Bed::At(float x, float z) const {
  const float dx = x - at_.x;
  const float dz = z - at_.z;
  const float rim = RimAt(std::atan2(dz, dx));
  const float in =
      1.0f - Smooth(0.35f * (rim - inner_) + inner_, rim, std::hypot(dx, dz));
  return 0.92f * in;
}

void Bed::AddTo(Triangles& marks, const Soil& soil) const {
  // In meters, as the triangles of a bed may cut across the ground's.
  constexpr float kOver = 0.04f;
  constexpr std::array<float, 3> kRings = {0.0f, 0.5f, 1.0f};
  const auto point = [&](int k, float out) {
    const float turn = kTurn * static_cast<float>(k) / kSides;
    const float reach = std::lerp(inner_, rims_.at(k % kSides), out);
    const float x = at_.x + reach * std::cos(turn);
    const float z = at_.z + reach * std::sin(turn);
    return Vector3{x, soil.HeightAt(x, z) + kOver, z};
  };
  const auto tint = [&](const Vector3& at, float out) {
    Color color = soil.At(at.x, at.z).litter;
    color.a = out >= 1.0f ? 0
                          : static_cast<unsigned char>(std::clamp(
                                248.0f * At(at.x, at.z), 0.0f, 248.0f));
    return color;
  };
  const Vector3 up{0.0f, 1.0f, 0.0f};
  // The ground inside of the trunk shows while the trunk fades.
  const Vector3 middle{at_.x, soil.HeightAt(at_.x, at_.z) + kOver, at_.z};
  const Color core = tint(middle, 0.0f);
  for (int k = 0; k < kSides; ++k) {
    const Vector3 from = point(k, 0.0f);
    const Vector3 to = point(k + 1, 0.0f);
    marks.Add({middle, to, from}, {up, up, up},
              {core, tint(to, 0.0f), tint(from, 0.0f)});
    for (std::size_t j = 0; j + 1 < kRings.size(); ++j) {
      const Vector3 a = point(k, kRings[j]);
      const Vector3 b = point(k + 1, kRings[j]);
      const Vector3 c = point(k + 1, kRings[j + 1]);
      const Vector3 d = point(k, kRings[j + 1]);
      const Color near_a = tint(a, kRings[j]);
      const Color near_b = tint(b, kRings[j]);
      const Color far_c = tint(c, kRings[j + 1]);
      const Color far_d = tint(d, kRings[j + 1]);
      marks.Add({a, b, c}, {up, up, up}, {near_a, near_b, far_c});
      marks.Add({a, c, d}, {up, up, up}, {near_a, far_c, far_d});
    }
  }
}

void Blend(Triangles& triangles, int first, Vector3 middle, const Butt& butt,
           const Bed& bed, const Soil& soil) {
  const float size = std::clamp(butt.girth / kUsualGirth, 0.7f, 2.4f);
  for (int triangle = first; triangle < triangles.size(); ++triangle) {
    if (triangles.ColorOf(triangle).a != kBark) {
      continue;
    }
    const std::array<Vector3, 3> corners = triangles.Corners(triangle);
    const std::array<float, 3> free = FreeOf(corners, soil);
    if (std::ranges::min(free) > kSteepest * kReach * size) {
      continue;
    }
    std::array<Triangles::Ground, 3> grounds;
    for (std::size_t k = 0; k < 3; ++k) {
      const Vector3 at = corners[k];
      const Soil::Ground ground = soil.At(at.x, at.z);
      const float bare =
          std::lerp(kBareTrunk, kBareRoot,
                    Smooth(butt.flare, butt.flare + 0.6f * butt.girth,
                           std::hypot(at.x - middle.x, at.z - middle.z)));
      grounds[k] = {
          .color = ColorLerp(ground.color, ground.litter, bed.At(at.x, at.z)),
          .up = ground.up,
          .over = free[k] * ground.up.y / size +
                  bare * Smooth(0.015f, 0.075f, free[k] * ground.up.y)};
    }
    triangles.Bury(triangle, grounds);
  }
}

void BlendRock(Triangles& triangles, int first, float metres, float litter,
               const Stones& stones, const Soil& soil) {
  // Meters over the ground, as a share of the rock's width.
  constexpr float kStained = 0.25f;
  const float size = std::clamp(0.17f * metres, 0.06f, 0.6f);
  for (int triangle = first; triangle < triangles.size(); ++triangle) {
    const std::array<Vector3, 3> corners = triangles.Corners(triangle);
    const std::array<float, 3> free = FreeOf(corners, soil);
    const Color bare = triangles.ColorOf(triangle);
    std::array<Triangles::Ground, 3> grounds;
    std::array<Color, 3> colors;
    for (std::size_t k = 0; k < 3; ++k) {
      const Soil::Ground ground = soil.At(corners[k].x, corners[k].z);
      const float over = free[k] * ground.up.y / size;
      const Color earth = ColorLerp(ground.color, ground.litter, litter);
      grounds[k] = {.color = ColorLerp(earth, stones.top,
                                       Smooth(kReach, 1.25f * kReach, over)),
                    .up = ground.up,
                    .over = over};
      const float low = 1.0f - Smooth(0.0f, kStained * metres, free[k]);
      colors[k] = ColorLerp(bare, stones.foot, stones.foot_share * low);
      colors[k].a = bare.a;
    }
    triangles.Paint(triangle, colors);
    triangles.Bury(triangle, grounds);
  }
}

}  // namespace nanommo
