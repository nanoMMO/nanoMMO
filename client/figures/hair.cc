#include "client/figures/hair.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/spread.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// Places along a lock. One more than the pieces.
constexpr int kPlaces = 8;

// Head radii between two steps of a path.
constexpr float kStep = 0.05f;

float Saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }

float Smooth(float from, float to, float x) {
  const float t = Saturate((x - from) / (to - from));
  return t * t * (3.0f - 2.0f * t);
}

uint32_t Mixed(uint32_t x) {
  x ^= x >> 16U;
  x *= 0x7feb352dU;
  x ^= x >> 15U;
  x *= 0x846ca68bU;
  x ^= x >> 16U;
  return x;
}

// In [0, 1).
float Dice(uint32_t a, uint32_t b) {
  return static_cast<float>(Mixed(a * 0x9E3779B1U ^ Mixed(b + 0x51U)) >> 8U) /
         static_cast<float>(1U << 24U);
}

float Swing(uint32_t a, uint32_t b) { return 2.0f * Dice(a, b) - 1.0f; }

// Signed distance, negative inside.
float Ellipsoid(Vector3 p, Vector3 radii) {
  const float k0 = Vector3Length(Vector3Divide(p, radii));
  const float k1 =
      Vector3Length(Vector3Divide(p, Vector3Multiply(radii, radii)));
  return k1 > 0.0f ? k0 * (k0 - 1.0f) / k1
                   : -std::min({radii.x, radii.y, radii.z});
}

template <typename Field>
Vector3 Gradient(const Field& f, Vector3 p) {
  constexpr float kNear = 0.01f;
  return Vector3Normalize(
      {f({p.x + kNear, p.y, p.z}) - f({p.x - kNear, p.y, p.z}),
       f({p.x, p.y + kNear, p.z}) - f({p.x, p.y - kNear, p.z}),
       f({p.x, p.y, p.z + kNear}) - f({p.x, p.y, p.z - kNear})});
}

// `round` goes from 0 in front to 1 behind.
float HeightAt(const figures::Heights& heights, float round) {
  if (round < 0.25f) {
    return Lerp(heights.front(), heights.temple(), Smooth(0.08f, 0.25f, round));
  }
  if (round < 0.5f) {
    return Lerp(heights.temple(), heights.side(), Smooth(0.25f, 0.5f, round));
  }
  return Lerp(heights.side(), heights.back(), Smooth(0.5f, 0.9f, round));
}

Vector3 WayOf(const figures::Offset& to) {
  return Vector3Normalize({to.x(), to.y(), to.z()});
}

// Along the great circle between two unit vectors.
Vector3 Between(Vector3 from, Vector3 to, float share) {
  const float angle =
      std::acos(std::clamp(Vector3DotProduct(from, to), -1.0f, 1.0f));
  if (angle < 1e-3f) {
    return to;
  }
  return Vector3Scale(
      Vector3Add(Vector3Scale(from, std::sin((1.0f - share) * angle)),
                 Vector3Scale(to, std::sin(share * angle))),
      1.0f / std::sin(angle));
}

// The way along the surface of the head, for what isn't on the head as well.
Vector3 Along(Vector3 way, Vector3 normal) {
  const Vector3 flat = Vector3Subtract(
      way, Vector3Scale(normal, Vector3DotProduct(way, normal)));
  return Vector3Length(flat) > 1e-4f ? Vector3Normalize(flat)
                                     : Vector3{0.0f, -1.0f, 0.0f};
}

using Path = std::array<Vector3, kPlaces>;

// kPlaces of them, at the same distance from one another.
Path Even(const std::vector<Vector3>& path) {
  std::vector<float> at(path.size(), 0.0f);
  for (std::size_t i = 1; i < path.size(); ++i) {
    at[i] = at[i - 1] + Vector3Distance(path[i], path[i - 1]);
  }
  Path even;
  std::size_t next = 1;
  for (int i = 0; i < kPlaces; ++i) {
    const float want =
        at.back() * static_cast<float>(i) / static_cast<float>(kPlaces - 1);
    while (next + 1 < path.size() && at[next] < want) {
      ++next;
    }
    const float length = std::max(at[next] - at[next - 1], 1e-5f);
    even[i] = Vector3Lerp(path[next - 1], path[next],
                          Saturate((want - at[next - 1]) / length));
  }
  return even;
}

struct Shape {
  float width = 0.1f;
  float thickness = 0.05f;
  // Where it begins to taper.
  float taper = 0.5f;
  // Width at the root as a share of the width.
  float root = 0.6f;
  float shade = 1.0f;
};

class Barber {
 public:
  Barber(const figures::Locks& style, const std::function<float(Vector3)>& body)
      : style_(style),
        body_(body),
        front_(WayOf(style.front())),
        crown_(WayOf(style.crown())),
        parted_(std::atan2(style.front().x(), style.front().z())) {}

  Haircut Cut() {
    if (style_.layers_size() > 0) {
      Cap();
    }
    for (int layer = 0; layer < style_.layers_size(); ++layer) {
      Lay(style_.layers(layer), static_cast<uint32_t>(layer));
    }
    if (style_.has_tail()) {
      Tie(style_.tail());
    }
    if (style_.has_beard()) {
      Grow(style_.beard());
    }
    return std::move(hair_);
  }

 private:
  static float Head(Vector3 p) { return Vector3Length(p) - 1.0f; }

  float Scalp(Vector3 p) const {
    return Head(p) - style_.volume() * (0.6f + 0.4f * Smooth(-0.2f, 0.9f, p.y));
  }

  // What the middle of a lock of half this width doesn't go through.
  float Solid(Vector3 p, float width = 0.0f) const {
    // The face and what is ahead of it, for hair to fall to both sides.
    const float face =
        p.z < 0.1f
            ? 9.0f
            : Ellipsoid({p.x, p.y + 0.45f, 0.0f},
                        {0.6f + 0.7f * width, 0.8f + 0.3f * width, 9.0f});
    return std::min({Scalp(p), body_(p), face});
  }

  // The hairline in a direction around the head.
  Vector3 LineAt(float turn) const {
    const float round = std::fabs(std::remainder(turn, 2.0f * kPi)) / kPi;
    const float y = std::clamp(HeightAt(style_.line(), round), -0.95f, 0.95f);
    const float out = std::sqrt(1.0f - y * y);
    return {std::sin(turn) * out, y, std::cos(turn) * out};
  }

  // The place on the parting that hair falls from, by where it falls. The front
  // end has the hair over the face, and the crown that of the back.
  Vector3 PartingAt(float round) const {
    return Between(front_, crown_, Saturate((round - 0.1f) / 0.45f));
  }

  int Add(Haircut::Corner corner) {
    hair_.corners.push_back(corner);
    return static_cast<int>(hair_.corners.size()) - 1;
  }

  void Face(int a, int b, int c, int lock) {
    hair_.triangles.push_back({a, b, c});
    hair_.locks.push_back(lock);
  }

  // The scalp under the locks, dark and closed.
  void Cap() {
    constexpr int kAround = 28;
    constexpr int kRings = 6;
    const Vector3 top = Vector3Normalize({0.0f, 1.0f, -0.15f});
    std::vector<int> before;
    for (int ring = 0; ring <= kRings; ++ring) {
      const float share = static_cast<float>(ring) / kRings;
      std::vector<int> now;
      for (int i = 0; i < kAround; ++i) {
        const float turn = 2.0f * kPi * static_cast<float>(i) / kAround;
        const Vector3 way = Between(top, LineAt(turn), share);
        // Down to the skin at the hairline.
        const float off = ring == kRings ? 0.0f : -0.03f - Scalp(way);
        now.push_back(Add({.at = Vector3Scale(way, 1.0f + off),
                           .normal = way,
                           .shade = 0.72f}));
      }
      for (int i = 0; i < kAround && ring > 0; ++i) {
        const int j = (i + 1) % kAround;
        Face(before[i], now[i], now[j], -1);
        if (ring > 1) {
          Face(before[i], now[j], before[j], -1);
        }
      }
      before = std::move(now);
    }
  }

  // Follows the head for as long as that faces up, and falls from there.
  Path Fall(Vector3 root, Vector3 heading, const figures::Layer& layer,
            float end, float clearance) const {
    const auto solid = [&](Vector3 p) { return Solid(p, layer.width()); };
    const auto scalp = [this](Vector3 p) { return Scalp(p); };
    std::vector<Vector3> path = {root};
    Vector3 p = root;
    float length = 0.0f;
    for (int i = 0; i < 160; ++i) {
      heading =
          Vector3Normalize(Vector3Add(heading, {0.0f, -layer.gravity(), 0.0f}));
      Vector3 next = Vector3Add(p, Vector3Scale(heading, kStep));
      // Off the scalp at the root, and up to the layer from there.
      const float off = clearance * Smooth(0.05f, 0.7f, length);
      for (int push = 0; push < 3; ++push) {
        const float d = solid(next);
        if (d < off) {
          next = Vector3Add(next, Vector3Scale(Gradient(solid, next), off - d));
          continue;
        }
        const float over = scalp(next);
        const Vector3 out = Gradient(scalp, next);
        if (out.y <= style_.hug() || over > off + 0.4f) {
          break;
        }
        next = Vector3Subtract(next, Vector3Scale(out, over - off));
      }
      // Ends on a shoulder.
      if (length > 0.6f && body_(next) < off + 0.02f &&
          Gradient(body_, next).y > 0.45f) {
        break;
      }
      const Vector3 went = Vector3Subtract(next, p);
      if (Vector3Length(went) < 1e-4f) {
        break;
      }
      heading = Vector3Normalize(went);
      length += Vector3Length(went);
      p = next;
      path.push_back(p);
      if (length > 0.25f &&
          (p.y < end || (layer.length() > 0.0f && length > layer.length()))) {
        break;
      }
    }
    return Even(path);
  }

  // Over the head to the tie.
  Path Combed(Vector3 line, const figures::Layer& layer) const {
    const Vector3 tie = WayOf(style_.tail().at());
    Path path;
    for (int i = 0; i < kPlaces; ++i) {
      const float t = static_cast<float>(i) / (kPlaces - 1);
      const Vector3 way = Between(line, tie, 0.99f * t);
      const float off =
          Lerp(-0.02f, layer.lift() + 0.02f, Smooth(0.0f, 0.3f, t));
      path[i] = Vector3Scale(way, 1.0f + off - Scalp(way));
    }
    return path;
  }

  void Lay(const figures::Layer& layer, uint32_t number) {
    const int count = static_cast<int>(layer.count());
    const bool around = layer.from() == 0.0f && layer.to() == 0.0f;
    const float from = around ? -kPi : layer.from() * DEG2RAD;
    const float to = around ? kPi : layer.to() * DEG2RAD;
    std::vector<Path> paths(count);
    const auto seed = [&](int lock) {
      return number * 1000U + static_cast<uint32_t>(lock);
    };
    Spread(count, [&](int lock) {
      const uint32_t dice = seed(lock);
      const float share =
          (static_cast<float>(lock) + 0.5f + 0.3f * Swing(dice, 1)) /
          static_cast<float>(count);
      const float turn = Lerp(from, to, share);
      const float round = std::fabs(std::remainder(turn, 2.0f * kPi)) / kPi;
      const Vector3 line = LineAt(turn);
      if (layer.tied()) {
        paths[lock] = Combed(line, layer);
        return;
      }
      const Vector3 parting = PartingAt(round);
      const float at =
          std::clamp(layer.at() + 0.06f * Swing(dice, 2), 0.02f, 0.97f);
      const Vector3 way = Between(parting, line, at);
      const Vector3 root = Vector3Scale(way, 1.0f - 0.03f - Scalp(way));
      Vector3 heading =
          Along(Vector3Subtract(Between(parting, line, at + 0.03f), way), way);
      const float ahead = 1.0f - Smooth(0.12f, 0.34f, round);
      heading = Vector3RotateByAxisAngle(heading, way,
                                         layer.sweep() * DEG2RAD * ahead);
      const float end =
          HeightAt(layer.ends(), round) + layer.uneven() * Swing(dice, 3);
      paths[lock] = Fall(root, heading, layer, end,
                         layer.lift() + layer.thickness() * 0.5f);
    });
    for (int lock = 0; lock < count; ++lock) {
      Path path = paths[lock];
      const uint32_t dice = seed(lock);
      // Two neighbors share a tip.
      const int mate = lock ^ 1;
      if (mate < count) {
        const Vector3 tip =
            Vector3Lerp(paths[lock].back(), paths[mate].back(), 0.5f);
        const Vector3 by = Vector3Scale(Vector3Subtract(tip, path.back()),
                                        layer.clump() * Dice(dice / 2, 4));
        for (int i = 0; i < kPlaces; ++i) {
          const float t = static_cast<float>(i) / (kPlaces - 1);
          path[i] = Vector3Add(path[i], Vector3Scale(by, t * t));
        }
      }
      Bend(path, layer, dice);
      Sweep(path, {.width = layer.width() * Lerp(0.72f, 1.25f, Dice(dice, 5)),
                   .thickness = layer.thickness(),
                   .taper = layer.taper(),
                   .root = layer.tied() || layer.at() > 0.7f ? 0.95f : 0.6f});
    }
  }

  // The turn of the tips and the waves.
  void Bend(Path& path, const figures::Layer& layer, uint32_t dice) const {
    const Path straight = path;
    for (int i = 1; i < kPlaces; ++i) {
      const float t = static_cast<float>(i) / (kPlaces - 1);
      const Vector3 along = Vector3Normalize(Vector3Subtract(
          straight[std::min(i + 1, kPlaces - 1)], straight[i - 1]));
      const Vector3 out = OutOf(straight[i], along);
      const Vector3 side = Vector3CrossProduct(along, out);
      const float turned = Smooth(0.45f, 1.0f, t);
      const float swing =
          layer.wave() * Smooth(0.0f, 0.5f, t) *
          std::sin(2.0f * kPi * (layer.waves() * t + Dice(dice, 6)));
      path[i] = Vector3Add(
          path[i],
          Vector3Add(Vector3Scale(out, layer.flick() * turned * turned),
                     Vector3Scale(side, swing)));
    }
    const auto solid = [&](Vector3 p) { return Solid(p, layer.width()); };
    for (int i = 1; i < kPlaces; ++i) {
      if (const float d = solid(path[i]); d < 0.02f) {
        path[i] = Vector3Add(path[i],
                             Vector3Scale(Gradient(solid, path[i]), 0.02f - d));
      }
    }
  }

  // Away from the middle of the head, or from the neck below it.
  static Vector3 OutOf(Vector3 at, Vector3 along) {
    const Vector3 axis = {0.0f, std::clamp(at.y, -2.5f, 0.0f), -0.1f};
    return Along(Vector3Subtract(at, axis), along);
  }

  // A lock of three edges on the outside and a flat inside, for the part that
  // hangs free.
  //
  //          ridge
  //        .-''|''-.
  //   left ----+---- right
  void Sweep(const Path& path, const Shape& shape) {
    const int lock = locks_++;
    std::array<std::array<int, 3>, kPlaces> rings{};
    std::array<std::array<int, 2>, kPlaces> under{};
    std::array<bool, kPlaces> hangs{};
    const float lean = 0.25f * Swing(static_cast<uint32_t>(lock), 7);
    for (int i = 0; i < kPlaces; ++i) {
      const float t = static_cast<float>(i) / (kPlaces - 1);
      const Vector3 along = Vector3Normalize(Vector3Subtract(
          path[std::min(i + 1, kPlaces - 1)], path[std::max(i - 1, 0)]));
      const Vector3 out = OutOf(path[i], along);
      const Vector3 side = Vector3CrossProduct(along, out);
      const float narrow =
          1.0f -
          std::pow(Saturate((t - shape.taper) / (1.0f - shape.taper)), 1.6f);
      const float width = std::max(
          shape.width * Lerp(shape.root, 1.0f, Smooth(0.0f, 0.35f, t)) * narrow,
          0.004f);
      const float thick = shape.thickness *
                          Lerp(0.5f, 1.0f, Smooth(0.0f, 0.3f, t)) *
                          std::sqrt(std::max(narrow, 0.0f));
      const float shade = shape.shade *
                          Lerp(0.74f, 1.0f, Smooth(0.0f, 0.4f, t)) *
                          Lerp(1.0f, 1.06f, Smooth(0.6f, 1.0f, t));
      // The edges reach down to what it lies on, and close the gap from the
      // side.
      hangs[i] = Scalp(path[i]) > 0.16f + shape.thickness || path[i].y < -0.45f;
      const float drop = hangs[i] ? 0.0f
                                  : std::clamp(Scalp(path[i]) + 0.05f, 0.0f,
                                               2.0f * shape.thickness);
      const auto rim = [&](float to) {
        const Vector3 at =
            Vector3Add(path[i], Vector3Subtract(Vector3Scale(side, to * width),
                                                Vector3Scale(out, drop)));
        return Haircut::Corner{
            .at = at,
            .normal = Vector3Normalize(Vector3Add(
                Vector3Scale(out, 0.55f), Vector3Scale(side, 0.85f * to))),
            .shade = 0.8f * shade,
            .across = 0.5f + 0.5f * to};
      };
      const Haircut::Corner ridge{
          .at = Vector3Add(path[i], Vector3Add(Vector3Scale(side, lean * width),
                                               Vector3Scale(out, thick))),
          .normal = out,
          .shade = shade,
          .across = 0.5f + 0.5f * lean};
      rings[i] = {Add(rim(-1.0f)), Add(ridge), Add(rim(1.0f))};
      for (int k = 0; k < 2; ++k) {
        Haircut::Corner inside = hair_.corners[rings[i][2 * k]];
        inside.normal = Vector3Negate(out);
        inside.shade = 0.55f * shape.shade;
        under[i][k] = hangs[i] ? Add(inside) : -1;
      }
    }
    for (int i = 0; i + 1 < kPlaces; ++i) {
      for (int k = 0; k < 2; ++k) {
        const int a = rings[i][k];
        const int b = rings[i][k + 1];
        const int c = rings[i + 1][k + 1];
        const int d = rings[i + 1][k];
        Face(a, b, c, lock);
        Face(a, c, d, lock);
      }
      if (hangs[i] && hangs[i + 1]) {
        Face(under[i][0], under[i + 1][1], under[i][1], lock);
        Face(under[i][0], under[i + 1][0], under[i + 1][1], lock);
      }
    }
  }

  void Tie(const figures::Tail& tail) {
    const Vector3 way = WayOf(tail.at());
    const Vector3 knot = Vector3Scale(way, 1.06f - Scalp(way));
    const int count = static_cast<int>(tail.count());
    const Vector3 left = {1.0f, 0.0f, 0.0f};
    if (tail.plait()) {
      Plait(tail, knot, way);
      return;
    }
    const auto solid = [this](Vector3 p) { return Solid(p); };
    for (int lock = 0; lock < count; ++lock) {
      const auto dice = 7000U + static_cast<uint32_t>(lock);
      const float turn = 2.0f * kPi * (static_cast<float>(lock) + 0.5f) /
                         static_cast<float>(count);
      const Vector3 up = Vector3CrossProduct(way, left);
      const Vector3 off = Vector3Add(Vector3Scale(left, std::cos(turn)),
                                     Vector3Scale(up, std::sin(turn)));
      const float length = tail.length() * Lerp(0.8f, 1.08f, Dice(dice, 1));
      std::vector<Vector3> path;
      const float beside =
          tail.fan() * (2.0f * (static_cast<float>(lock) + 0.5f) /
                            static_cast<float>(count) -
                        1.0f);
      Vector3 p = Vector3Add(
          knot, Vector3Add(Vector3Scale(off, 0.05f), {beside, 0.0f, 0.0f}));
      Vector3 heading = Vector3Normalize(Vector3Add(
          Vector3Scale(way, 1.0f),
          Vector3Add(Vector3Scale(off, 0.35f), {0, tail.lift(), 0})));
      const int steps = static_cast<int>(std::ceil(length / kStep));
      for (int k = 0; k < steps; ++k) {
        path.push_back(p);
        const float t = static_cast<float>(k) * kStep / length;
        heading = Vector3Normalize(
            Vector3Add(heading, {0.0f, -tail.gravity(), 0.0f}));
        p = Vector3Add(p, Vector3Scale(heading, kStep));
        if (const float d = Solid(p); d < 0.06f) {
          p = Vector3Add(p, Vector3Scale(Gradient(solid, p), 0.06f - d));
        }
        // Apart in the middle and together at the tip.
        const float apart =
            tail.spread() * std::sin(kPi * std::min(t * 1.1f, 1.0f));
        p = Vector3Add(p, Vector3Scale({off.x, 0.0f, 0.4f * off.z},
                                       apart * kStep / length *
                                           (t < 0.45f ? 2.0f : -1.6f)));
      }
      Path even = Even(path);
      figures::Layer waves;
      waves.set_wave(tail.wave());
      waves.set_waves(1.2f);
      Bend(even, waves, dice);
      Sweep(even, {.width = tail.width() * Lerp(0.75f, 1.2f, Dice(dice, 2)),
                   .thickness = tail.thickness(),
                   .taper = 0.45f,
                   .root = tail.loose() ? 1.0f : 0.45f});
    }
    if (!tail.loose()) {
      Band(knot, way);
    }
  }

  // Locks that cross from both sides, each over the one before.
  void Plait(const figures::Tail& tail, Vector3 knot, Vector3 way) {
    const int count = static_cast<int>(tail.count());
    const auto solid = [this](Vector3 p) { return Solid(p); };
    std::vector<Vector3> spine;
    Vector3 p = knot;
    Vector3 heading =
        Vector3Normalize(Vector3Add(way, {0.0f, tail.lift(), 0.0f}));
    const float step = tail.length() / static_cast<float>(count);
    const int parts = static_cast<int>(std::ceil(step / kStep));
    for (int i = 0; i <= count + 1; ++i) {
      spine.push_back(p);
      for (int k = 0; k < parts; ++k) {
        heading = Vector3Normalize(
            Vector3Add(heading, {0.0f, -tail.gravity(), 0.0f}));
        p = Vector3Add(p,
                       Vector3Scale(heading, step / static_cast<float>(parts)));
        if (const float d = Solid(p); d < 0.1f) {
          p = Vector3Add(p, Vector3Scale(Gradient(solid, p), 0.1f - d));
        }
      }
    }
    for (int i = 0; i < count; ++i) {
      const float t = static_cast<float>(i) / static_cast<float>(count);
      const float wide = tail.width() * (1.0f - 0.45f * t);
      const float side = i % 2 == 0 ? 1.0f : -1.0f;
      const Vector3 along =
          Vector3Normalize(Vector3Subtract(spine[i + 1], spine[i]));
      const Vector3 out = OutOf(spine[i], along);
      const Vector3 left = Vector3Scale(Vector3CrossProduct(along, out), side);
      std::vector<Vector3> path;
      for (int k = 0; k < 10; ++k) {
        const float s = static_cast<float>(k) / 9.0f;
        const Vector3 at =
            Vector3Lerp(spine[i], spine[std::min(i + 2, count + 1)], s);
        const float bow = std::sin(kPi * s);
        path.push_back(Vector3Add(
            at, Vector3Add(
                    Vector3Scale(left, wide * (0.95f * bow - 0.35f * s)),
                    Vector3Scale(out, 0.7f * tail.thickness() * (bow + s)))));
      }
      Sweep(Even(path), {.width = wide * 0.62f,
                         .thickness = tail.thickness(),
                         .taper = 0.6f,
                         .root = 0.5f});
    }
    // What is left of it under the last crossing.
    for (int k = 0; k < 3; ++k) {
      const Vector3 from = spine[count];
      const float turn = static_cast<float>(k - 1);
      std::vector<Vector3> path;
      for (int i = 0; i < 6; ++i) {
        const float s = static_cast<float>(i) / 5.0f;
        path.push_back(
            Vector3Add(from, {0.12f * turn * std::sin(kPi * 0.8f * s),
                              -0.42f * s, 0.03f * static_cast<float>(k % 2)}));
      }
      Sweep(Even(path), {.width = tail.width() * 0.4f,
                         .thickness = tail.thickness(),
                         .taper = 0.3f,
                         .root = 0.6f});
    }
  }

  // The string of a tail.
  void Band(Vector3 knot, Vector3 way) {
    constexpr int kSides = 8;
    const Vector3 left = Along({1.0f, 0.0f, 0.0f}, way);
    const Vector3 up = Vector3CrossProduct(way, left);
    std::vector<int> before;
    for (int ring = 0; ring < 3; ++ring) {
      const float along = 0.08f * static_cast<float>(ring);
      const float radius = ring == 1 ? 0.2f : 0.15f;
      std::vector<int> now;
      for (int i = 0; i < kSides; ++i) {
        const float turn = 2.0f * kPi * static_cast<float>(i) / kSides;
        const Vector3 off = Vector3Add(Vector3Scale(left, std::cos(turn)),
                                       Vector3Scale(up, std::sin(turn)));
        now.push_back(
            Add({.at = Vector3Add(knot, Vector3Add(Vector3Scale(way, along),
                                                   Vector3Scale(off, radius))),
                 .normal = off,
                 .shade = 0.4f}));
      }
      for (int i = 0; i < kSides && ring > 0; ++i) {
        const int j = (i + 1) % kSides;
        Face(before[i], before[j], now[j], -1);
        Face(before[i], now[j], now[i], -1);
      }
      before = std::move(now);
    }
  }

  // Over the jaw, open around the mouth.
  void Grow(const figures::Beard& beard) {
    constexpr int kAround = 22;
    constexpr int kRings = 5;
    constexpr float kWide = 0.58f * kPi;
    const auto top = [&](float turn) {
      const float round = std::fabs(turn) / kPi;
      return Lerp(beard.chin(), beard.cheek(), Smooth(0.06f, 0.3f, round));
    };
    std::vector<int> before;
    for (int ring = 0; ring <= kRings; ++ring) {
      const float share = static_cast<float>(ring) / kRings;
      std::vector<int> now;
      for (int i = 0; i <= kAround; ++i) {
        const float turn = Lerp(-kWide, kWide, static_cast<float>(i) / kAround);
        const float y = Lerp(top(turn), -0.97f, share);
        const float out = std::sqrt(1.0f - y * y);
        const Vector3 way = {std::sin(turn) * out, y, std::cos(turn) * out};
        const bool rim = ring == 0 || i == 0 || i == kAround;
        now.push_back(
            Add({.at = Vector3Scale(way, rim ? 1.0f : 1.0f + beard.thickness()),
                 .normal = way,
                 .shade = 0.7f}));
      }
      for (int i = 0; i < kAround && ring > 0; ++i) {
        Face(before[i], now[i], now[i + 1], -1);
        Face(before[i], now[i + 1], before[i + 1], -1);
      }
      before = std::move(now);
    }
    const int count = static_cast<int>(beard.count());
    for (int row = 0; row < 2; ++row) {
      for (int lock = 0; lock < count; ++lock) {
        const auto dice = 9000U + static_cast<uint32_t>(100 * row + lock);
        const float turn =
            0.86f * kWide *
            (2.0f * (static_cast<float>(lock) + 0.5f + 0.25f * Swing(dice, 1)) /
                 static_cast<float>(count) -
             1.0f);
        const float low = Lerp(top(turn), -0.9f, row == 0 ? 0.5f : 0.12f);
        const float ahead = std::cos(0.8f * turn);
        const float length =
            (row == 0 ? 0.3f + beard.length() * ahead * ahead
                      : 0.42f + 0.5f * beard.length() * ahead * ahead) *
            Lerp(0.8f, 1.15f, Dice(dice, 2));
        std::vector<Vector3> path;
        for (int i = 0; i < 8; ++i) {
          const float s = static_cast<float>(i) / 7.0f;
          const float y = low - length * s;
          // Down over the skin to the chin, and straight on from there.
          const float on = std::max(y, -0.72f);
          const float out = std::sqrt(1.0f - on * on);
          const float off = 1.0f + beard.thickness() * (row == 0 ? 0.6f : 1.2f);
          const float close = 1.0f - 0.45f * Smooth(-0.72f, -1.7f, y);
          path.push_back({std::sin(turn) * out * off * close, y,
                          std::cos(turn) * out * off *
                              (1.0f - 0.12f * Smooth(-0.72f, -1.7f, y))});
        }
        Sweep(Even(path), {.width = 0.17f * Lerp(0.8f, 1.2f, Dice(dice, 3)),
                           .thickness = 0.06f,
                           .taper = 0.35f,
                           .root = 0.55f,
                           .shade = row == 0 ? 0.88f : 1.0f});
      }
    }
    for (const float side : {-1.0f, 1.0f}) {
      if (!beard.moustache()) {
        break;
      }
      std::vector<Vector3> path;
      for (int i = 0; i < 8; ++i) {
        const float s = static_cast<float>(i) / 7.0f;
        const float x = side * (0.02f + 0.46f * s);
        const float y = -0.4f - 0.02f * s - 0.3f * s * s;
        const float z = std::sqrt(std::max(1.0f - x * x - y * y, 0.05f));
        path.push_back(Vector3Scale({x, y, z}, 1.05f));
      }
      Sweep(Even(path),
            {.width = 0.085f, .thickness = 0.07f, .taper = 0.4f, .root = 0.8f});
    }
  }

  const figures::Locks& style_;
  const std::function<float(Vector3)>& body_;
  Vector3 front_;
  Vector3 crown_;
  // Angle around the head of the front end of the parting.
  float parted_;
  int locks_ = 0;
  Haircut hair_;
};

}  // namespace

Haircut Grow(const figures::Locks& style,
             const std::function<float(Vector3)>& body) {
  return Barber(style, body).Cut();
}

float ToneOf(int lock, uint32_t way) {
  return lock < 0
             ? 1.0f
             : Lerp(0.86f, 1.08f, Dice(static_cast<uint32_t>(lock), 40U + way));
}

}  // namespace nanommo
