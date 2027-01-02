#include "client/figures/rays.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include <raymath.h>

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};
// Seconds.
constexpr float kRayLife = 0.4f;
constexpr float kPillarLife = 0.55f;
constexpr float kRibbonLife = 0.55f;

// Without the alpha of a light, which is the strength.
Color ColorOf(const Moment& m) {
  Color color = m.Main();
  color.a = 255;
  return color;
}

// A straight needle, whose white core is as thick as a pixel or two from any
// distance.
void AddNeedle(Canvas& canvas, Vector3 root, Vector3 tip, float wide,
               Color color) {
  constexpr float kPixels = 0.009f;
  constexpr float kBelly = 0.35f;
  const Vector3 way = Vector3Subtract(tip, root);
  const auto rib = [&](float u, float share) {
    const Vector3 at = Vector3Lerp(root, tip, u);
    const Vector3 to_eye = Vector3Subtract(canvas.eye, at);
    const float half =
        std::max(0.5f * wide, kPixels * Vector3Length(to_eye)) * share;
    const Vector3 side = Vector3Normalize(Vector3CrossProduct(way, to_eye));
    return Strokes::Rib{
        .at = at, .side = Vector3Scale(side, half), .along = u, .color = color};
  };
  canvas.strokes.Strip(
      std::array{rib(0.0f, 0.1f), rib(kBelly, 1.0f), rib(1.0f, 0.02f)});
}

void DrawNeedles(const Moment& m, Canvas& canvas, float age, float heft) {
  constexpr float kGolden = 2.39996f;
  // Meters, which keeps the rays of the largest lights on the screen.
  constexpr float kLongest = 11.0f;
  // Clear of the blast in the middle.
  constexpr float kFromMiddle = 0.6f;
  constexpr float kShoots = 0.09f;
  constexpr float kStagger = 0.04f;
  const int count =
      std::max(static_cast<int>((7.0f + 11.0f * heft) * m.many), 4);
  const float reach = std::min(m.fx.size() * (0.55f + 0.55f * heft), kLongest);
  const float begin = 2.0f * PI * m.Random(0, 20);
  const Color color = ColorOf(m);
  canvas.strokes.Use({.style = Strokes::Style::kSpark,
                      .bright = 1.9f * m.calm,
                      .cover = 0.35f,
                      .seed = 0.0f});
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float t = age - kStagger * m.Random(i, 21);
    if (t <= 0.0f || t >= kRayLife) {
      continue;
    }
    const float turn = begin + kGolden * static_cast<float>(k);
    const float rise = (0.04f + 1.15f * m.Random(i, 22)) * 0.9f;
    const Vector3 way{std::cos(rise) * std::cos(turn), std::sin(rise),
                      std::cos(rise) * std::sin(turn)};
    const float far = reach * (0.45f + 0.55f * m.Random(i, 23));
    const float tip = far * EaseOut(std::min(t / kShoots, 1.0f));
    const float root =
        far * EaseIn(std::clamp(
                  (t - 0.4f * kShoots) / (kRayLife - kStagger - 0.4f * kShoots),
                  0.0f, 1.0f));
    if (root >= tip) {
      continue;
    }
    AddNeedle(canvas, Vector3Add(m.at, Vector3Scale(way, root + kFromMiddle)),
              Vector3Add(m.at, Vector3Scale(way, tip + kFromMiddle)),
              0.16f + 0.12f * heft, color);
  }
}

// A column in two flat tones that opens within a few frames, narrows upward and
// closes to a thread, with thinner threads beside it.
void DrawPillar(const Moment& m, Canvas& canvas, float age, float heft) {
  constexpr float kOpens = 0.05f;
  if (age >= kPillarLife) {
    return;
  }
  const float u = age / kPillarLife;
  const float open =
      EaseOut(std::min(age / kOpens, 1.0f)) * std::pow(1.0f - u, 1.6f);
  const float high = (5.0f + 5.0f * heft) * (0.8f + 0.2f * EaseOut(u));
  const Vector3 foot = OnGround(canvas.terrain, m.at, {0.0f, 0.0f}, 0.02f);
  const auto column = [&](Vector3 at, float tall, float half, Color color) {
    const Vector3 to_eye = Vector3Subtract(canvas.eye, at);
    const Vector3 side =
        Vector3Scale(Vector3Normalize(Vector3CrossProduct(kUp, to_eye)), half);
    const auto rib = [&](float v, float wide, float left) {
      return Strokes::Rib{.at = Vector3Add(at, {0.0f, v * tall, 0.0f}),
                          .side = Vector3Scale(side, wide),
                          .along = v * tall,
                          .color = Fade(color, left)};
    };
    canvas.strokes.Strip(
        std::array{rib(0.0f, 1.5f, 1.0f), rib(0.12f, 1.0f, 1.0f),
                   rib(0.55f, 0.6f, 0.9f), rib(1.0f, 0.12f, 0.0f)});
  };
  const Color color = ColorOf(m);
  canvas.strokes.Use({.style = Strokes::Style::kGlow,
                      .bright = 1.1f * m.calm,
                      .cover = 0.25f,
                      .seed = 0.0f});
  column(foot, high, 0.62f * heft * open, Fade(color, 0.55f));
  canvas.strokes.Use({.style = Strokes::Style::kGlow,
                      .bright = 2.0f * m.calm,
                      .cover = 1.0f,
                      .seed = 0.0f});
  column(foot, 0.92f * high, 0.26f * heft * open, Hot(color, 0.9f));
  constexpr int kThreads = 5;
  for (int k = 0; k < kThreads; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float turn = 2.0f * PI * m.Random(i, 24);
    const float out = 0.5f + 0.9f * m.Random(i, 25);
    const Vector3 at =
        Vector3Add(foot, {out * std::cos(turn), 0.0f, out * std::sin(turn)});
    column(at, high * (0.35f + 0.4f * m.Random(i, 26)), 0.035f * open,
           Hot(color, 0.6f));
  }
}

// Two strokes of the brush that swing out past the place, each on a
// different slope, which keeps them from closing into a ring.
void DrawRibbons(const Moment& m, Canvas& canvas, float age, float heft) {
  constexpr int kSteps = 22;
  constexpr int kRibbons = 2;
  constexpr float kDraws = 0.2f;
  if (age >= kRibbonLife) {
    return;
  }
  const float gone = std::clamp(
      (age - 0.6f * kDraws) / (kRibbonLife - 0.6f * kDraws), 0.0f, 1.0f);
  const float reach = std::min(0.3f * m.fx.size(), 3.6f) * (0.7f + 0.5f * heft);
  const float way = m.Random(0, 27) < 0.5f ? -1.0f : 1.0f;
  for (int k = 0; k < kRibbons; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float begin =
        2.0f * PI * (m.Random(0, 28) + static_cast<float>(k) / kRibbons);
    const float sweep = way * PI * (0.65f + 0.3f * m.Random(i, 29));
    const float slope = (k == 0 ? 0.45f : -0.45f) - 0.3f * m.Random(i, 30);
    const float steepest = begin + 0.5f * sweep;
    std::array<Vector3, kSteps + 1> points;
    for (int s = 0; s <= kSteps; ++s) {
      const float u = static_cast<float>(s) / kSteps;
      const float turn = begin + sweep * u;
      const float out = reach * (0.35f + 0.65f * Smooth(u));
      const float up = 0.4f + slope * out * std::cos(turn - steepest + 0.9f);
      points[s] =
          Vector3Add(m.at, {out * std::cos(turn), up, out * std::sin(turn)});
    }
    PaintLine(canvas, points,
              {.wide = (0.24f + 0.22f * heft) * (1.0f - 0.4f * gone),
               .color = ColorOf(m),
               .bright = 1.7f * m.calm,
               .cover = 0.9f,
               .seed = m.Random(i, 31),
               .swell = 0.6f,
               .to = EaseOut(std::min(age / kDraws, 1.0f)),
               .left = 1.0f - 1.1f * gone,
               .ahead = 0.6f});
  }
}

// How heavy a blow is, by the seconds that the light takes to go out.
float HeftOf(float stay) {
  constexpr float kPlain = 0.2f;
  constexpr float kHeavy = 0.7f;
  return std::clamp((stay - kPlain) / (kHeavy - kPlain), 0.0f, 1.0f);
}

}  // namespace

void DrawRays(const Moment& m, Canvas& canvas) {
  // Below it are the basic attacks, which land once a second.
  constexpr float kRaysFrom = 0.15f;
  constexpr float kRibbonsFrom = 0.25f;
  constexpr float kPillarFrom = 0.5f;
  const float age = m.age - m.span;
  const float heft = HeftOf(m.stay);
  if (age <= 0.0f || heft < kRaysFrom) {
    return;
  }
  if (heft > kPillarFrom) {
    DrawPillar(m, canvas, age, heft);
  }
  if (heft > kRibbonsFrom) {
    DrawRibbons(m, canvas, age, heft);
  }
  DrawNeedles(m, canvas, age, heft);
}

}  // namespace nanommo
