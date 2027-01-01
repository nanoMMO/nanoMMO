#include "client/figures/bamboo.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include <raymath.h>

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};

struct Stalk {
  /// On the ground, and where the top is at rest.
  Vector3 root;
  Vector3 top;
  /// Seconds into the cast. Full grown at `grown`, and pushed off at `left`.
  float grown = 0.0f;
  float left = 0.0f;
  /// Direction that it's pushed in and falls to.
  Vector3 away;
  uint32_t number = 0;
};

// Meters between the nodes.
constexpr float kNode = 0.42f;

void AddStalk(const Moment& m, Canvas& canvas, const Stalk& stalk) {
  constexpr int kSides = 6;
  constexpr float kGrows = 0.24f;
  constexpr float kStump = 0.35f;
  const float grown = (m.now - stalk.grown + kGrows) / kGrows;
  if (grown <= 0.0f) {
    return;
  }
  const uint32_t n = stalk.number;
  const float gone = m.Gone();
  const float cut = std::max(m.age - m.span, 0.0f);
  const float left = std::clamp(2.2f * (1.0f - gone), 0.0f, 1.0f);
  const Vector3 whole = Vector3Subtract(stalk.top, stalk.root);
  const float length = Vector3Length(whole);
  const float tall = length * EaseOut(std::min(grown, 1.0f));
  const float since = m.now - stalk.left;
  const float sway = since > 0.0f ? 0.16f * length * std::exp(-3.5f * since) *
                                        std::sin(17.0f * since)
                                  : 0.0f;
  // Radians that the part over the cut has tipped by, faster as it falls.
  const float tips =
      std::min(2.6f * cut * cut * (0.8f + 0.5f * m.Random(n, 1)), 0.47f * PI);
  const Vector3 axis = Vector3Normalize(Vector3CrossProduct(kUp, stalk.away));
  const float stump = std::min(kStump * (0.7f + m.Random(n, 2)), tall);
  const auto middle = [&](float along) {
    const float share = along / length;
    Vector3 at = Vector3Add(stalk.root, Vector3Scale(whole, share));
    return Vector3Add(at, Vector3Scale(stalk.away, sway * share * share));
  };
  const Vector3 hinge = middle(stump);
  const float slid = 0.25f * EaseOut(std::min(cut / 0.15f, 1.0f));
  const auto place = [&](Vector3 at, bool over) {
    if (!over || cut <= 0.0f) {
      return at;
    }
    at = Vector3Add(hinge, Vector3RotateByAxisAngle(Vector3Subtract(at, hinge),
                                                    axis, tips));
    return Vector3Add(at, Vector3Scale(stalk.away, slid));
  };
  const Color light = m.Main();
  const Color dark =
      m.fx.shades_size() > 0 ? m.Shade(0) : ColorLerp(light, BLACK, 0.4f);
  const float thick = 0.5f * m.fx.size() * (0.8f + 0.4f * m.Random(n, 3));
  const auto ring = [&](float along, float wide) {
    std::array<Vector3, kSides> corners;
    const Vector3 at = middle(along);
    for (int i = 0; i < kSides; ++i) {
      const float turn = 2.0f * PI * static_cast<float>(i) / kSides;
      corners[i] =
          Vector3Add(at, {wide * std::sin(turn), 0.0f, wide * std::cos(turn)});
    }
    return corners;
  };
  const auto band = [&](float from, float to, float below, float above,
                        Color color, bool over) {
    const auto a = ring(from, below);
    const auto b = ring(to, above);
    for (int i = 0; i < kSides; ++i) {
      const int j = (i + 1) % kSides;
      const Finish how{.glow = 0.08f, .gloss = 0.25f, .left = left};
      canvas.pieces.Add(place(a[i], over), place(a[j], over), place(b[j], over),
                        color, how);
      canvas.pieces.Add(place(a[i], over), place(b[j], over), place(b[i], over),
                        color, how);
    }
  };
  uint32_t node = 0;
  for (float from = 0.0f; from < tall; ++node) {
    const bool over = from >= stump - 0.01f;
    const float next = over ? from + kNode : std::min(from + kNode, stump);
    const float to = std::min(next, tall);
    const float share = from / length;
    const float wide = thick * (1.0f - 0.35f * share);
    const Color color = ColorLerp(
        light, dark, 0.25f * m.Random(8 * n + node, 4) + 0.2f * (1.0f - share));
    band(from, to, wide, 0.94f * wide, color, over);
    if (to == next) {
      band(to - 0.03f, to + 0.02f, 1.2f * wide, 1.2f * wide, dark, over);
    }
    // Leaves on the upper half, open once the stalk has passed them.
    if (share > 0.4f && to == next) {
      for (uint32_t side = 0; side < 2; ++side) {
        const uint32_t i = 64 * n + 2 * node + side;
        const float opened =
            std::clamp((tall - to) / (0.25f * length), 0.0f, 1.0f);
        const float turn = 2.0f * PI * m.Random(i, 5);
        const Vector3 way = Vector3Normalize(
            {std::sin(turn), -0.35f + 0.3f * m.Random(i, 6), std::cos(turn)});
        const float size = 0.55f * opened * (0.7f + 0.6f * m.Random(i, 7));
        if (size > 0.03f && m.Random(i, 8) < m.many) {
          canvas.pieces.Add(
              Pieces::Shape::kLeaf,
              Laid(place(Vector3Add(middle(to), Vector3Scale(way, 0.3f * size)),
                         over),
                   over && cut > 0.0f
                       ? Vector3RotateByAxisAngle(way, axis, tips)
                       : way,
                   kUp, {0.32f * size, 0.32f * size, size}),
              dark, light, {.glow = 0.12f, .left = left});
        }
      }
    }
    from = next;
  }
}

}  // namespace

void DrawBamboo(const Moment& m, Canvas& canvas) {
  uint32_t number = 0;
  const Stature* mark = nullptr;
  float first = 0.0f;
  float tallest = 0.0f;
  for (std::size_t i = 0; i + 1 < m.perches.size(); ++i) {
    const Perch& perch = m.perches[i];
    if (mark == nullptr) {
      mark = &perch.mark;
      first = perch.at;
    }
    const Vector3 feet = Vector3Transform({}, Turned(perch.place));
    const Vector3 ground = OnGround(canvas.terrain, feet, {0.0f, 0.0f}, 0.0f);
    // Over the target there's no place for one to grow.
    const float out =
        std::hypot(feet.x - perch.mark.at.x, feet.z - perch.mark.at.z);
    if (feet.y < ground.y + 0.5f ||
        out < 0.5f * std::min(perch.mark.half_wide, perch.mark.half_long) +
                  0.4f) {
      continue;
    }
    Vector3 away = Vector3Subtract(feet, perch.mark.at);
    away.y = 0.0f;
    away = Vector3Normalize(away);
    tallest = std::max(tallest, feet.y - ground.y);
    // The root is a little further out, and the stalk leans in.
    const Vector2 lean{0.12f * (feet.y - ground.y) * away.x,
                       0.12f * (feet.y - ground.y) * away.z};
    AddStalk(m, canvas,
             {.root = OnGround(canvas.terrain, feet, lean, -0.05f),
              .top = feet,
              .grown = perch.at,
              .left = m.perches[i + 1].at,
              .away = away,
              .number = number++});
  }
  if (mark == nullptr) {
    return;
  }
  const float around = std::max(mark->half_wide, mark->half_long);
  const int more = m.Count();
  for (int k = 0; k < more; ++k) {
    const uint32_t n = number++;
    const float turn = 2.0f * PI *
                       (static_cast<float>(k) + 0.6f * m.Random(n, 9)) /
                       static_cast<float>(more);
    const float out = around + 1.1f + 1.3f * m.Random(n, 10);
    const Vector3 away{std::sin(turn), 0.0f, std::cos(turn)};
    const Vector3 root = OnGround(canvas.terrain, mark->at,
                                  {out * away.x, out * away.z}, -0.05f);
    const float tall =
        std::max(tallest, 1.6f) * (0.6f + 0.6f * m.Random(n, 11));
    AddStalk(m, canvas,
             {.root = root,
              .top = Vector3Add(
                  root, {0.1f * tall * away.x, tall, 0.1f * tall * away.z}),
              .grown = first + 0.35f * m.Random(n, 12),
              .left = first + 0.5f * m.Random(n, 13),
              .away = away,
              .number = n});
  }
}

}  // namespace nanommo
