#include "client/figures/arts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include <raymath.h>

#include "client/figures/blasts.h"
#include "client/figures/showpieces.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kGravity = 9.8f;

/// How a kind of piece looks and falls.
struct Kind {
  Pieces::Shape shape;
  /// In meters.
  Vector3 size;
  float glow = 0.0f;
  float gloss = 0.0f;
  /// In m/s as it floats down, or 0 to fall like a stone.
  float falls = 0.0f;
};

Kind KindOf(skills::Fx::Piece piece) {
  using S = Pieces::Shape;
  switch (piece) {
    case skills::Fx::LEAF:
      return {S::kLeaf, {0.38f, 0.38f, 0.42f}, 0.12f, 0.0f, 0.75f};
    case skills::Fx::FEATHER:
      return {S::kFeather, {0.42f, 0.42f, 0.5f}, 0.35f, 0.15f, 0.55f};
    case skills::Fx::SNOW:
      return {S::kFlake, {0.19f, 0.19f, 0.19f}, 0.4f, 0.6f, 0.5f};
    case skills::Fx::FOIL:
      return {S::kFoil, {0.15f, 0.15f, 0.19f}, 0.3f, 1.0f, 0.7f};
    case skills::Fx::SPLINTER:
      return {S::kSplinter, {0.2f, 0.2f, 0.36f}, 0.3f, 1.0f, 0.0f};
    case skills::Fx::STONE:
      return {S::kStone, {0.2f, 0.16f, 0.2f}, 0.0f, 0.0f, 0.0f};
    case skills::Fx::EMBER:
      return {S::kGem, {0.055f, 0.075f, 0.055f}, 1.0f, 0.0f, -0.5f};
    case skills::Fx::TWINKLE:
      return {S::kFlake, {0.24f, 0.24f, 0.24f}, 0.75f, 0.0f, 0.9f};
    default:
      return {S::kPetal, {0.24f, 0.24f, 0.22f}, 0.22f, 0.0f, 0.6f};
  }
}

Color Vary(Color color, float dice) {
  return dice < 0.5f ? ColorLerp(color, BLACK, 0.3f * (0.5f - dice))
                     : ColorLerp(color, WHITE, 0.3f * (dice - 0.5f));
}

void AddPiece(const Moment& m, Canvas& canvas, uint32_t i, const Kind& kind,
              Vector3 at, float t, float spin, float shrunk, float left) {
  const Color color = Vary(m.Shade(i), m.Random(i, 40));
  const float size = shrunk * (0.7f + 0.6f * m.Random(i, 41));
  if (size <= 0.02f) {
    return;
  }
  float glow = kind.glow;
  if (m.fx.piece() == skills::Fx::TWINKLE) {
    glow *= 0.65f + 0.35f * std::sin(6.0f * t + 40.0f * m.Random(i, 42));
  }
  // The root's a little darker, which gives a petal some depth.
  canvas.pieces.Add(
      kind.shape,
      Tumbled(at, {m.Random(i, 43), m.Random(i, 44), m.Random(i, 45)}, spin,
              Vector3Scale(kind.size, size)),
      ColorLerp(color, BLACK, 0.25f), color,
      {.glow = glow, .gloss = kind.gloss, .left = left});
}

void DrawScatter(const Moment& m, Canvas& canvas) {
  const Kind kind = KindOf(m.fx.piece());
  const float life = m.span + m.stay;
  const float tilt = m.fx.angle() * DEG2RAD;
  const int count = m.Count();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float t = m.age - 0.12f * m.span * m.Random(i, 0);
    const float mine = life * (0.6f + 0.4f * m.Random(i, 1));
    if (t < 0.0f || t > mine) {
      continue;
    }
    const float turn = 2.0f * PI * m.Random(i, 2);
    const float rise =
        Clamp(tilt + 0.7f * (m.Random(i, 3) - 0.5f), -0.2f, 0.5f * PI);
    const float reach = m.fx.size() * (0.35f + 0.65f * m.Random(i, 4));
    const Vector3 way{std::cos(rise) * std::sin(turn), std::sin(rise),
                      std::cos(rise) * std::cos(turn)};
    Vector3 at;
    float spin = 0.0f;
    if (kind.falls == 0.0f) {
      const float speed = std::sqrt(reach * kGravity) * 1.05f;
      const Vector3 start = Vector3Add(m.at, Vector3Scale(way, 0.15f));
      at = Vector3Add(start, Vector3Scale(way, speed * t));
      at.y -= 0.5f * kGravity * t * t;
      const float ground =
          canvas.terrain.HeightUnder(at.x, m.at.y, at.z) + 0.04f;
      if (at.y < ground) {
        // It lies where it came down.
        const float vy = speed * way.y;
        const float drop = start.y - ground;
        const float landed =
            (vy + std::sqrt(std::max(vy * vy + 2.0f * kGravity * drop, 0.0f))) /
            kGravity;
        const float then = std::min(landed, t);
        at = Vector3Add(start, Vector3Scale(way, speed * then));
        at.y = canvas.terrain.HeightUnder(at.x, m.at.y, at.z) + 0.04f;
        spin = 9.0f * then;
      } else {
        spin = 9.0f * t;
      }
    } else {
      constexpr float kDrag = 3.2f;
      const float gone = 1.0f - std::exp(-kDrag * t);
      at = Vector3Add(m.at, Vector3Scale(way, reach * gone));
      const float phase = 6.3f * m.Random(i, 5);
      const float sway = 0.22f * std::min(t, 1.0f);
      const float blown = 0.4f * std::max(t - 0.25f, 0.0f);
      at.x += sway * std::sin(3.1f * t + phase) + blown * canvas.wind.x;
      at.z += sway * std::cos(2.6f * t + phase) + blown * canvas.wind.y;
      const float slow = std::max(t - 0.2f, 0.0f);
      at.y -= kind.falls * (0.7f + 0.6f * m.Random(i, 6)) * slow * slow /
              (slow + 0.35f);
      const float ground =
          canvas.terrain.HeightUnder(at.x, m.at.y, at.z) + 0.05f;
      const float aloft = std::max(at.y - ground, 0.0f);
      at.y = ground + aloft;
      spin =
          (3.0f + 4.0f * m.Random(i, 7)) * (1.0f - std::exp(-1.4f * t)) * 1.5f;
    }
    const float grown = std::min(t / 0.06f, 1.0f);
    const float ending = std::clamp((mine - t) / (0.35f * mine), 0.0f, 1.0f);
    AddPiece(m, canvas, i, kind, at, t, spin, grown * std::sqrt(ending),
             std::min(1.0f, 0.35f + 0.9f * ending));
  }
}

void DrawPull(const Moment& m, Canvas& canvas) {
  const Kind kind = KindOf(m.fx.piece());
  const int count = m.Count();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float t = (m.age / m.span - 0.45f * m.Random(i, 0)) / 0.55f;
    if (t < 0.0f || t > 1.0f) {
      continue;
    }
    const float in = 1.0f - t * t;
    const float turn = 2.0f * PI * m.Random(i, 1) + 2.6f * (1.0f - in);
    const float rise = (m.Random(i, 2) - 0.35f) * 1.1f;
    const float far = m.fx.size() * (0.6f + 0.4f * m.Random(i, 3)) * in;
    Vector3 at = Vector3Add(
        m.at, {far * std::cos(rise) * std::sin(turn), far * std::sin(rise),
               far * std::cos(rise) * std::cos(turn)});
    at.y =
        std::max(at.y, canvas.terrain.HeightUnder(at.x, m.at.y, at.z) + 0.06f);
    AddPiece(m, canvas, i, kind, at, m.age, 5.0f * m.age,
             std::min(t / 0.2f, 1.0f) * (0.35f + 0.65f * in), 1.0f);
  }
}

// Off the ground into the turns of the wind, and out along them at the end.
void DrawWhirl(const Moment& m, Canvas& canvas) {
  constexpr float kTurns = 2.3f;
  const Kind kind = KindOf(m.fx.piece());
  const float life = m.span + m.stay;
  const int count = m.Count();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float late = 0.2f * m.span * m.Random(i, 0);
    const float t = m.age - late;
    const float mine = life * (0.7f + 0.3f * m.Random(i, 1)) - late;
    if (t < 0.0f || t > mine) {
      continue;
    }
    const float turning = m.span - late;
    const float u = std::min(t / turning, 1.0f);
    const float out = m.fx.size() * (0.5f + 0.5f * m.Random(i, 2));
    const float first = 2.0f * PI * m.Random(i, 3);
    const auto place = [&](float share) {
      const float turn =
          first - 2.0f * PI * kTurns * share * share * (1.6f - 0.6f * share);
      const float far = out * (0.95f - 0.35f * std::sin(PI * share) + 0.1f);
      const float high = 0.1f +
                         (0.5f + 1.3f * m.Random(i, 4)) * Smooth(share * 1.3f) +
                         0.12f * std::sin(3.0f * turn);
      return Vector3{far * std::sin(turn), high, far * std::cos(turn)};
    };
    Vector3 off = place(u);
    float spin = 8.0f * t;
    if (t > turning) {
      constexpr float kDrag = 2.6f;
      const float since = t - turning;
      const Vector3 way = Vector3Normalize(Vector3Subtract(off, place(0.97f)));
      const float speed = 7.0f * (0.6f + 0.5f * m.Random(i, 5));
      const float flown = speed * (1.0f - std::exp(-kDrag * since)) / kDrag;
      off = Vector3Add(off, Vector3Scale(way, flown));
      const float phase = 6.3f * m.Random(i, 6);
      off.x += 0.2f * std::sin(3.0f * since + phase) * std::min(since, 1.0f) +
               0.35f * since * canvas.wind.x;
      off.z += 0.2f * std::cos(2.5f * since + phase) * std::min(since, 1.0f) +
               0.35f * since * canvas.wind.y;
      off.y +=
          0.5f * since - (0.6f + 0.5f * m.Random(i, 7)) * since * since * 0.9f;
      spin = 8.0f * turning + 4.0f * (1.0f - std::exp(-since)) * 2.0f;
    }
    Vector3 at = Vector3Add(m.feet, off);
    at.y = std::max(at.y,
                    canvas.terrain.HeightUnder(at.x, m.feet.y, at.z) + 0.05f);
    const float ending = std::clamp((mine - t) / (0.3f * mine), 0.0f, 1.0f);
    AddPiece(m, canvas, i, kind, at, t, spin,
             std::min(t / 0.12f, 1.0f) * std::sqrt(ending),
             std::min(1.0f, 0.35f + 0.9f * ending));
  }
}

// Ribbons that wind up round the player, one hem over another.
void DrawWind(const Moment& m, Canvas& canvas) {
  constexpr int kSteps = 30;
  constexpr float kTurns = 2.3f;
  const float gone = m.Gone();
  const float u = std::min(m.age / m.span, 1.0f);
  const int count = std::max(static_cast<int>(m.fx.count()), 1);
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float share = (static_cast<float>(k) + 0.5f) / count;
    const float high = 0.25f + 1.15f * share;
    const float far = m.fx.size() * (0.6f + 0.4f * share) *
                      (0.55f + 0.45f * EaseOut(u) + 0.25f * gone);
    const float curl = (0.95f + 0.5f * m.Random(i, 1)) * PI;
    const float first = 2.0f * PI * (share * 2.0f + 0.2f * m.Random(i, 2));
    const float head =
        first - 2.0f * PI * kTurns * u * u * (1.6f - 0.6f * u) - 0.9f * gone;
    std::array<Strokes::Rib, kSteps + 1> ribs;
    const float wide = (0.3f + 0.14f * m.Random(i, 3)) * m.fx.size() / 2.5f;
    for (int j = 0; j <= kSteps; ++j) {
      const float along = static_cast<float>(j) / kSteps;
      const float turn = head + curl * (1.0f - along);
      const float wave =
          0.16f * std::sin(3.0f * turn + 2.0f * share) * (0.4f + 0.6f * along);
      const float out = far * (1.0f - 0.18f * (1.0f - along));
      Vector3 at = Vector3Add(
          m.feet, {out * std::sin(turn), high + wave - 0.25f * (1.0f - along),
                   out * std::cos(turn)});
      at.y = std::max(at.y,
                      canvas.terrain.HeightUnder(at.x, m.feet.y, at.z) + 0.1f);
      const float full =
          std::pow(std::sin(PI * std::pow(along, 1.7f) * 0.97f + 0.05f), 0.8f);
      const Vector3 lean = Vector3Normalize(
          {0.45f * std::sin(turn), 1.0f, 0.45f * std::cos(turn)});
      const float left = std::min({m.age / 0.12f, 1.0f}) *
                         std::clamp(1.0f - gone * 1.2f, 0.0f, 1.0f);
      ribs[j] = {.at = at,
                 .side = Vector3Scale(lean, wide * full),
                 .along = far * curl * along + 5.0f * m.age,
                 .color = Fade(m.Shade(i), left * (0.35f + 0.65f * along))};
    }
    canvas.strokes.Use({.style = Strokes::Style::kWind,
                        .bright = 1.5f * m.calm,
                        .cover = 0.95f,
                        .seed = m.Random(i, 4)});
    canvas.strokes.Strip(ribs);
  }
}

/// The way of a blade told larger than it was, as an animator would.
struct Sweep {
  Vector3 pivot;
  /// Across each other in the plane of the cut, the first where it ends.
  Vector3 end;
  Vector3 onward;
  /// In meters.
  float radius = 1.0f;
};

std::optional<Sweep> SweepOf(const Moment& m) {
  // In meters over the feet, about where the arms turn round.
  constexpr float kShoulders = 1.2f;
  const float start = m.now - m.age;
  const float finish = start + m.span;
  Sweep sweep;
  Vector3 around{};
  std::optional<Vector3> before;
  Vector3 last{};
  for (const BladeAt& blade : m.blade) {
    if (blade.at < start - 0.004f || blade.at > finish + 0.004f) {
      continue;
    }
    sweep.pivot = Vector3Add(blade.feet, {0.0f, kShoulders, 0.0f});
    last = Vector3Subtract(blade.tip, sweep.pivot);
    sweep.radius = std::max(sweep.radius, Vector3Length(last));
    if (before) {
      around = Vector3Add(around, Vector3CrossProduct(*before, last));
    }
    before = last;
  }
  if (!before || Vector3Length(around) < 1e-4f) {
    return std::nullopt;
  }
  // No two cuts are quite in the same plane.
  const Vector3 way = Vector3Normalize(last);
  around = Vector3RotateByAxisAngle(Vector3Normalize(around), way,
                                    0.3f * (m.Random(0, 7) - 0.5f));
  sweep.onward = Vector3Normalize(Vector3CrossProduct(around, way));
  sweep.end = Vector3CrossProduct(sweep.onward, around);
  return sweep;
}

void DrawBrush(const Moment& m, Canvas& canvas) {
  constexpr int kSteps = 26;
  const std::optional<Sweep> sweep = SweepOf(m);
  if (!sweep) {
    return;
  }
  const float gone = m.Gone();
  // Slow to leave, and there at once.
  const float drawn = 1.0f - std::pow(1.0f - m.Done(), 1.8f);
  const float arc = m.fx.angle() * DEG2RAD;
  const float past = 0.14f * arc;
  const float wide = m.fx.size() * (1.0f - 0.25f * gone);
  const float squeezed = 0.86f + 0.1f * m.Random(0, 8);
  std::array<Strokes::Rib, kSteps + 1> ribs;
  float along = 0.0f;
  for (int i = 0; i <= kSteps; ++i) {
    const float share = static_cast<float>(i) / kSteps;
    const float u = drawn * share;
    const float turn = past - arc * (1.0f - u);
    const Vector3 out = Vector3Add(Vector3Scale(sweep->end, std::cos(turn)),
                                   Vector3Scale(sweep->onward, std::sin(turn)));
    const float far = sweep->radius * (1.0f + 0.16f * EaseOut(gone)) *
                      (squeezed + 0.2f * std::sin(PI * u));
    // Thin as it touches down, full past the middle, and off to a point.
    const float full = std::pow(std::sin(PI * std::pow(u, 1.5f)), 0.85f) *
                       std::min(1.0f, 12.0f * (1.0f - share) + 0.12f);
    const float half = 0.5f * wide * full + 0.006f;
    Vector3 at = Vector3Add(sweep->pivot, Vector3Scale(out, far - 0.6f * half));
    at.y = std::max(
        at.y, canvas.terrain.HeightUnder(at.x, sweep->pivot.y, at.z) + 0.08f);
    if (i > 0) {
      along += Vector3Distance(at, ribs[i - 1].at);
    }
    // Seen from its edge it would be a line, so it's half turned to the eye.
    const Vector3 onward =
        Vector3Subtract(Vector3Scale(sweep->onward, std::cos(turn)),
                        Vector3Scale(sweep->end, std::sin(turn)));
    Vector3 facing = Vector3Normalize(
        Vector3CrossProduct(onward, Vector3Subtract(canvas.eye, at)));
    if (Vector3DotProduct(facing, out) < 0.0f) {
      facing = Vector3Negate(facing);
    }
    const Vector3 side =
        Vector3Normalize(Vector3Add(out, Vector3Scale(facing, 0.8f)));
    const float dry = std::clamp(
        1.0f - 1.35f * gone + 0.6f * (u - 0.7f) * std::min(4.0f * gone, 1.0f),
        0.0f, 1.0f);
    ribs[i] = {.at = at,
               .side = Vector3Scale(side, half),
               .along = along,
               .color = Fade(m.Main(), dry)};
  }
  canvas.strokes.Use({.style = Strokes::Style::kBrush,
                      .bright = 1.35f * m.calm,
                      .cover = 1.0f,
                      .seed = m.Random(0, 1)});
  canvas.strokes.Strip(ribs);
  // Hairs of the brush that stray from it.
  for (uint32_t hair = 0; hair < 3; ++hair) {
    const float from = 0.12f + 0.4f * m.Random(hair, 2);
    const float to = 0.7f + 0.25f * m.Random(hair, 3);
    const float off =
        hair == 0 ? 1.3f : -1.25f - 0.4f * static_cast<float>(hair);
    std::vector<Strokes::Rib> stray;
    for (int i = 0; i <= kSteps; ++i) {
      const float u = static_cast<float>(i) / kSteps;
      if (u < from || u > to) {
        continue;
      }
      Strokes::Rib rib = ribs[i];
      rib.at = Vector3Add(rib.at, Vector3Scale(rib.side, off));
      rib.side = Vector3Scale(
          Vector3Normalize(rib.side),
          0.022f * std::sin(PI * (u - from) / (to - from)) + 0.003f);
      stray.push_back(rib);
    }
    canvas.strokes.Strip(stray);
  }
}

void DrawCut(const Moment& m, Canvas& canvas) {
  constexpr int kSteps = 14;
  constexpr float kDraw = 0.05f;
  const float slant =
      (m.fx.angle() + 14.0f * (m.Random(0, 0) - 0.5f)) * DEG2RAD;
  const float gone = m.Gone();
  const float length = m.fx.size() * (1.0f + 0.12f * EaseOut(gone));
  const Vector3 along = Vector3Add(Vector3Scale(canvas.right, std::cos(slant)),
                                   Vector3Scale(canvas.up, -std::sin(slant)));
  const Vector3 bow = Vector3CrossProduct(canvas.forward, along);
  const float bend = (m.Random(0, 1) < 0.5f ? -1.0f : 1.0f) *
                     (0.05f + 0.06f * m.Random(0, 2)) * length;
  std::array<Vector3, kSteps + 1> points;
  for (int i = 0; i <= kSteps; ++i) {
    const float u = static_cast<float>(i) / kSteps;
    points[i] = Vector3Add(
        m.at, Vector3Add(Vector3Scale(along, length * (u - 0.5f)),
                         Vector3Scale(bow, bend * std::sin(PI * u))));
  }
  PaintLine(canvas, points,
            {.wide = 0.13f * length * (1.0f - 0.35f * gone),
             .color = m.Main(),
             .bright = 2.0f * m.calm,
             .seed = m.Random(0, 3),
             .swell = 0.55f,
             .to = EaseOut(std::min(m.age / kDraw, 1.0f)),
             .left = 1.0f - 1.15f * gone,
             .ahead = 0.4f});
}

void DrawBurst(const Moment& m, Canvas& canvas) {
  const float u = m.Done();
  const float axis = -m.fx.angle() * DEG2RAD;
  const int count = std::max(static_cast<int>(m.fx.count()), 5);
  // Full for a frame or two, and then drawn out from its middle.
  const float out = EaseOut(std::clamp((u - 0.18f) / 0.82f, 0.0f, 1.0f));
  canvas.strokes.Use({.style = Strokes::Style::kGlow,
                      .bright = 1.4f * m.calm,
                      .cover = 1.0f,
                      .seed = 0.0f});
  const Vector3 middle =
      Vector3Subtract(m.at, Vector3Scale(canvas.forward, 0.35f));
  const auto point = [&](float turn, float far) {
    return Vector3Add(
        middle, Vector3Add(Vector3Scale(canvas.right, far * std::cos(turn)),
                           Vector3Scale(canvas.up, far * std::sin(turn))));
  };
  const Color color = m.Main();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float turn =
        2.0f * PI * (static_cast<float>(k) + 0.7f * m.Random(i, 0)) / count;
    const float lined = std::pow(std::abs(std::cos(turn - axis)), 3.0f);
    const float far = 0.5f * m.fx.size() * (0.4f + 0.45f * m.Random(i, 1)) *
                      (1.0f + 1.3f * lined);
    const float from = far * (0.06f + 0.9f * out);
    const float to = far * (0.85f + 0.3f * out);
    if (to <= from) {
      continue;
    }
    const float belly = from + 0.3f * (to - from);
    const float wide = 0.055f * m.fx.size() * (1.0f - out) *
                       (0.7f + 0.6f * m.Random(i, 2)) / std::max(belly, 0.05f);
    const Color hot = Hot(color, 0.85f * (1.0f - 0.7f * out));
    const Strokes::Corner root{point(turn, from), 0.0f, 0.0f, hot};
    const Strokes::Corner left{point(turn + wide, belly), 0.0f, 0.0f, color};
    const Strokes::Corner right{point(turn - wide, belly), 0.0f, 0.0f, color};
    const Strokes::Corner tip{point(turn, to), 0.0f, 0.0f, color};
    const Strokes::Corner core{point(turn, belly), 0.0f, 0.0f, hot};
    canvas.strokes.Add(root, left, core);
    canvas.strokes.Add(left, tip, core);
    canvas.strokes.Add(tip, right, core);
    canvas.strokes.Add(right, root, core);
  }
}

void DrawShock(const Moment& m, Canvas& canvas) {
  constexpr int kSides = 40;
  const float u = m.Done();
  const float front = m.fx.size() * EaseOut(u);
  const float left = 1.0f - u;
  // What's behind the front bends as if through glass.
  std::array<Strokes::Rib, kSides + 1> ribs;
  for (int i = 0; i <= kSides; ++i) {
    const float turn = 2.0f * PI * static_cast<float>(i) / kSides;
    const Vector3 way{std::sin(turn), 0.0f, std::cos(turn)};
    const Vector3 at =
        OnGround(canvas.terrain, m.at, {front * way.x, front * way.z}, 0.35f);
    Vector2 seen{Vector3DotProduct(way, canvas.right),
                 Vector3DotProduct(way, canvas.up)};
    seen = Vector2Scale(seen, 0.5f / std::max(Vector2Length(seen), 0.01f));
    const auto byte = [](float share) {
      return static_cast<unsigned char>(
          std::clamp(255.0f * (0.5f + share), 0.0f, 255.0f));
    };
    ribs[i] = {
        .at = at,
        .side = Vector3Add(Vector3Scale(way, 0.45f), {0.0f, 0.32f, 0.0f}),
        .along = 0.0f,
        .color = {byte(seen.x), byte(seen.y), 0,
                  static_cast<unsigned char>(255.0f * left * left * m.many)}};
  }
  canvas.strokes.Use({.style = Strokes::Style::kBend});
  canvas.strokes.Strip(ribs);
}

// Dust that rolls out low over the ground, and thins.
void DrawPuffs(const Moment& m, Canvas& canvas) {
  const float life = m.span + m.stay;
  const int count = m.Count();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float t = m.age - 0.08f * m.span * m.Random(i, 0);
    const float mine = life * (0.55f + 0.45f * m.Random(i, 1));
    if (t < 0.0f || t > mine) {
      continue;
    }
    const float u = t / mine;
    const float turn =
        2.0f * PI * (static_cast<float>(k) + 0.8f * m.Random(i, 2)) / count;
    const float far = m.fx.size() * (0.3f + 0.7f * EaseOut(u)) *
                      (0.7f + 0.3f * m.Random(i, 3));
    const float size = (0.3f + 0.3f * m.Random(i, 4)) *
                       std::min(0.5f * m.fx.size(), 1.3f) *
                       (0.4f + 0.6f * EaseOut(std::min(2.0f * u, 1.0f)));
    const Vector3 at =
        OnGround(canvas.terrain, m.at,
                 {far * std::sin(turn) + 0.4f * u * canvas.wind.x,
                  far * std::cos(turn) + 0.4f * u * canvas.wind.y},
                 (0.75f + 0.5f * u) * size);
    canvas.strokes.Use({.style = Strokes::Style::kDust,
                        .bright = 1.0f,
                        .cover = 0.9f,
                        .seed = m.Random(i, 5)});
    canvas.strokes.Sheet(at, Vector3Scale(canvas.right, 1.35f * size),
                         Vector3Scale(canvas.up, size),
                         Fade(m.Shade(i), std::pow(1.0f - u, 0.8f)));
  }
}

void DrawLance(const Moment& m, Canvas& canvas) {
  constexpr float kDraw = 0.05f;
  const float gone = m.Gone();
  const Vector3 ahead = AheadOf(m.yaw);
  const float length = m.fx.size();
  const Vector3 tail = Vector3Add(m.at, Vector3Scale(ahead, 0.3f));
  const Vector3 point = Vector3Add(m.at, Vector3Scale(ahead, length));
  const float drawn = EaseOut(std::min(m.age / kDraw, 1.0f));
  std::array<Vector3, 9> line;
  for (std::size_t i = 0; i < line.size(); ++i) {
    line[i] = Vector3Lerp(tail, point, static_cast<float>(i) / 8.0f);
  }
  PaintLine(canvas, line,
            {.wide = 0.1f * std::min(length, 3.6f) * (1.0f - 0.5f * gone),
             .color = m.Main(),
             .bright = 2.2f * m.calm,
             .seed = m.Random(0, 0),
             .swell = 0.35f,
             .from = 0.7f * EaseIn(gone),
             .to = drawn,
             .left = 1.0f - gone,
             .ahead = 0.5f});
  // Rings of air that it goes through, the first the widest.
  constexpr int kSides = 28;
  const Vector3 right = RightOf(m.yaw);
  const int rings = static_cast<int>(m.fx.count());
  for (int k = 0; k < rings; ++k) {
    const float share = (static_cast<float>(k) + 0.8f) / (rings + 0.4f);
    const float t = m.age - kDraw * share;
    if (t < 0.0f) {
      continue;
    }
    const float u = std::min(t / (m.span + m.stay), 1.0f);
    const float out = (0.2f + 0.75f * EaseOut(u)) * (1.15f - 0.55f * share);
    const Vector3 middle = Vector3Add(Vector3Lerp(tail, point, share),
                                      Vector3Scale(ahead, -0.25f * EaseOut(u)));
    std::array<Strokes::Rib, kSides + 1> ribs;
    for (int i = 0; i <= kSides; ++i) {
      const float turn = 2.0f * PI * static_cast<float>(i) / kSides;
      const Vector3 way = Vector3Add(Vector3Scale(right, std::cos(turn)),
                                     Vector3{0.0f, std::sin(turn), 0.0f});
      ribs[i] = {.at = Vector3Add(middle, Vector3Scale(way, out)),
                 .side = Vector3Add(Vector3Scale(way, 0.09f),
                                    Vector3Scale(ahead, -0.07f)),
                 .along = 2.0f * out * turn + 3.0f * share,
                 .color = Fade(m.Shade(static_cast<uint32_t>(k)),
                               std::pow(1.0f - u, 1.2f))};
    }
    canvas.strokes.Use({.style = Strokes::Style::kWind,
                        .bright = 1.15f * m.calm,
                        .cover = 1.0f,
                        .seed = m.Random(static_cast<uint32_t>(k), 1)});
    canvas.strokes.Strip(ribs);
  }
}

void DrawFlames(const Moment& m, Canvas& canvas) {
  constexpr int kSteps = 5;
  const float life = m.span + m.stay;
  const float arc =
      m.arc > 0.0f && m.fx.ahead() == 0.0f ? m.arc * DEG2RAD : 2.0f * PI;
  const int count = m.Count();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float share = 0.2f + 0.8f * std::sqrt(m.Random(i, 0));
    const float turn = m.yaw + arc * (m.Random(i, 1) - 0.5f);
    const float t = m.age - m.span * share;
    const float mine = m.stay * (0.45f + 0.55f * m.Random(i, 2));
    if (t < 0.0f || t > mine || life <= 0.0f) {
      continue;
    }
    const float u = t / mine;
    const float far = m.fx.size() * share;
    const float tall = (0.45f + 0.5f * m.Random(i, 3)) *
                       std::min(t / 0.1f, 1.0f) * (1.0f - 0.5f * u);
    const Vector3 root =
        OnGround(canvas.terrain, m.at,
                 {far * std::sin(turn), far * std::cos(turn)}, -0.02f);
    std::array<Strokes::Rib, kSteps + 1> ribs;
    for (int j = 0; j <= kSteps; ++j) {
      const float along = static_cast<float>(j) / kSteps;
      const float sway =
          0.12f * along * std::sin(7.0f * t - 3.0f * along + 9.0f * share);
      const float wide = 0.17f * std::pow(1.0f - along, 0.7f) *
                         (0.5f + 1.2f * std::min(along * 4.0f, 1.0f));
      ribs[j] = {
          .at = Vector3Add(root, Vector3Add(Vector3Scale(canvas.right, sway),
                                            {0.0f, tall * along, 0.0f})),
          .side = Vector3Scale(canvas.right, wide),
          .along = 1.4f * along - 2.4f * t,
          .color =
              Fade(m.Shade(i), (1.0f - 0.55f * along) * std::sqrt(1.0f - u))};
    }
    canvas.strokes.Use({.style = Strokes::Style::kFlame,
                        .bright = 1.7f * m.calm,
                        .cover = 0.9f,
                        .seed = m.Random(i, 4)});
    canvas.strokes.Strip(ribs);
  }
}

// A gem of light with a tail of wind, on a path that bows a little.
void DrawDart(const Moment& m, Canvas& canvas) {
  constexpr int kSteps = 16;
  if (m.blade.empty()) {
    return;
  }
  const float start = m.now - m.age;
  const auto left_at = std::ranges::find_if(
      m.blade, [start](const BladeAt& blade) { return blade.at >= start; });
  const Vector3 from =
      left_at == m.blade.end() ? m.blade.back().tip : left_at->tip;
  const float gone = m.Gone();
  const float bow = 0.09f * Vector3Distance(from, m.at) *
                    (m.Random(0, 0) < 0.5f ? -1.0f : 1.0f);
  const Vector3 right = RightOf(m.yaw);
  std::array<Vector3, kSteps + 1> path;
  for (int i = 0; i <= kSteps; ++i) {
    const float u = static_cast<float>(i) / kSteps;
    const float arch = std::sin(PI * u);
    path[i] = Vector3Add(Vector3Lerp(from, m.at, u),
                         Vector3Add(Vector3Scale(right, bow * arch),
                                    Vector3Scale(kUp, 0.3f * bow * arch)));
  }
  const float flown = m.Done();
  PaintLine(canvas, path,
            {.wide = 0.3f * m.fx.size(),
             .color = m.Main(),
             .bright = 2.0f * m.calm,
             .seed = m.Random(0, 1),
             .swell = 0.75f,
             .from = std::max(flown - 0.75f, EaseOut(gone)),
             .to = flown,
             .left = 1.0f - gone,
             .ahead = 0.5f});
  if (flown < 1.0f) {
    const Vector3 at = Vector3Lerp(from, m.at, flown);
    const float size = 0.3f * m.fx.size();
    canvas.pieces.Add(
        Pieces::Shape::kSplinter,
        Laid(at, Vector3Subtract(m.at, from), kUp, {size, size, 1.8f * size}),
        m.Main(), Hot(m.Main(), 0.6f), {.glow = 0.8f, .gloss = 1.0f});
  }
}

// Rings on the water and drops thrown up out of it.
void DrawSplash(const Moment& m, Canvas& canvas) {
  constexpr int kSides = 32;
  const float u = m.Done();
  const float radius = std::max(m.fx.size() * EaseOut(u), 0.05f);
  std::array<Strokes::Rib, kSides + 1> ribs;
  for (int i = 0; i <= kSides; ++i) {
    const float turn = 2.0f * PI * static_cast<float>(i) / kSides;
    const Vector3 way{std::sin(turn), 0.0f, std::cos(turn)};
    ribs[i] = {.at = Vector3Add(m.at, Vector3Add(Vector3Scale(way, radius),
                                                 {0.0f, 0.02f, 0.0f})),
               .side = Vector3Scale(way, 0.14f * radius),
               .along = radius * turn,
               .color = Fade(m.Main(), 0.8f * std::pow(1.0f - u, 1.5f))};
  }
  canvas.strokes.Use({.style = Strokes::Style::kWind,
                      .bright = 1.3f,
                      .cover = 0.8f,
                      .seed = m.Random(0, 9)});
  canvas.strokes.Strip(ribs);
  for (uint32_t i = 0; i < m.fx.count(); ++i) {
    const float up = 1.5f + 2.5f * m.Random(i, 0);
    const float out = m.fx.size() * (0.3f + 0.9f * m.Random(i, 1));
    const float turn = 2.0f * PI * m.Random(i, 2);
    if (m.age > 2.0f * up / kGravity) {
      continue;
    }
    const Vector3 at{m.at.x + out * m.age * std::sin(turn),
                     m.at.y + up * m.age - 0.5f * kGravity * m.age * m.age,
                     m.at.z + out * m.age * std::cos(turn)};
    canvas.pieces.Add(Pieces::Shape::kGem,
                      Laid(at, {0.0f, 0.0f, 1.0f}, kUp, {0.05f, 0.09f, 0.05f}),
                      m.Main(), WHITE, {.glow = 0.3f, .gloss = 1.0f});
  }
}

}  // namespace

float Random(uint32_t seed, uint32_t fx, uint32_t i, uint32_t what) {
  uint32_t h = seed * 0x9E3779B1u ^ (fx + 1) * 0x85EBCA77u ^
               (i + 1) * 0xC2B2AE3Du ^ (what + 1) * 0x27D4EB2Fu;
  h ^= h >> 15;
  h *= 0x2C1B3C6Du;
  h ^= h >> 12;
  h *= 0x297A2D39u;
  h ^= h >> 15;
  return static_cast<float>(h >> 8) / 16777216.0f;
}

float EaseOut(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }

float EaseIn(float t) { return t * t * t; }

float Smooth(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float Overshoot(float t) {
  constexpr float kBack = 1.7f;
  const float s = t - 1.0f;
  return 1.0f + s * s * ((kBack + 1.0f) * s + kBack);
}

Color Hot(Color color, float heat) {
  const unsigned char left = color.a;
  Color hot = ColorLerp(color, WHITE, std::clamp(heat, 0.0f, 1.0f));
  hot.a = left;
  return hot;
}

Vector3 AheadOf(float yaw) { return {std::sin(yaw), 0.0f, std::cos(yaw)}; }

Vector3 RightOf(float yaw) { return {-std::cos(yaw), 0.0f, std::sin(yaw)}; }

Vector3 OnGround(const Terrain& terrain, Vector3 middle, Vector2 off,
                 float above) {
  const float x = middle.x + off.x;
  const float z = middle.z + off.y;
  return {
      x,
      std::max(terrain.HeightUnder(x, middle.y, z), Terrain::kSeaLevel) + above,
      z};
}

float Moment::Done() const {
  return span > 0.0f ? std::clamp(age / span, 0.0f, 1.0f) : 1.0f;
}

float Moment::Gone() const {
  return stay > 0.0f ? std::clamp((age - span) / stay, 0.0f, 1.0f)
                     : (age > span ? 1.0f : 0.0f);
}

float Moment::Random(uint32_t i, uint32_t what) const {
  return nanommo::Random(seed, index, i, what);
}

Color Moment::Main() const {
  return fx.color() != 0 ? GetColor(fx.color()) : own;
}

Color Moment::Shade(uint32_t i) const {
  const int count = fx.shades_size();
  return count == 0 ? Main() : GetColor(fx.shades(static_cast<int>(i) % count));
}

int Moment::Count() const {
  const auto all = static_cast<float>(fx.count());
  return static_cast<int>(std::ceil(all * many));
}

void PaintLine(Canvas& canvas, std::span<const Vector3> points,
               const Paint& paint) {
  if (points.size() < 2 || paint.to <= paint.from || paint.left <= 0.0f) {
    return;
  }
  std::vector<float> lengths(points.size(), 0.0f);
  for (std::size_t i = 1; i < points.size(); ++i) {
    lengths[i] = lengths[i - 1] + Vector3Distance(points[i - 1], points[i]);
  }
  const float whole = lengths.back();
  if (whole <= 0.0f) {
    return;
  }
  const float power =
      std::log(0.5f) / std::log(std::clamp(paint.swell, 0.1f, 0.9f));
  std::vector<Strokes::Rib> ribs;
  const auto add = [&](Vector3 at, Vector3 way, float along) {
    const float u = along / whole;
    const float full =
        std::pow(std::max(std::sin(PI * std::pow(u, power)), 0.0f), paint.full);
    // Round at the pen, while it's still on its way.
    const float pen =
        paint.to < 1.0f
            ? std::sqrt(std::clamp(
                  (paint.to * whole - along) / (0.5f * paint.wide), 0.0f, 1.0f))
            : 1.0f;
    const float half = 0.5f * paint.wide * std::max(full * pen, 0.03f);
    const Vector3 side = Vector3Normalize(Vector3CrossProduct(
        way, paint.flat ? kUp : Vector3Subtract(canvas.eye, at)));
    const float dry = std::clamp(
        paint.left - paint.ahead * (1.0f - u) * (1.0f - paint.left) * 2.0f,
        0.0f, 1.0f);
    ribs.push_back({.at = at,
                    .side = Vector3Scale(side, half),
                    .along = along + paint.flow,
                    .color = Fade(paint.color, dry)});
  };
  const float from = paint.from * whole;
  const float to = paint.to * whole;
  for (std::size_t i = 1; i < points.size(); ++i) {
    const float a = lengths[i - 1];
    const float b = lengths[i];
    if (b <= from || a >= to || b <= a) {
      continue;
    }
    const Vector3 way = Vector3Subtract(points[i], points[i - 1]);
    const auto on = [&](float along) {
      return Vector3Lerp(points[i - 1], points[i], (along - a) / (b - a));
    };
    if (ribs.empty()) {
      add(on(std::max(a, from)), way, std::max(a, from));
    }
    const std::size_t next = std::min(i + 1, points.size() - 1);
    const Vector3 onward =
        b < to ? Vector3Subtract(points[next], points[i - 1]) : way;
    add(on(std::min(b, to)), onward, std::min(b, to));
  }
  canvas.strokes.Use({.style = paint.style,
                      .bright = paint.bright,
                      .cover = paint.cover,
                      .seed = paint.seed});
  canvas.strokes.Strip(ribs);
}

void DrawArt(const Moment& m, Canvas& canvas) {
  switch (m.fx.kind()) {
    case skills::Fx::SPLASH:
      DrawSplash(m, canvas);
      break;
    case skills::Fx::DART:
      DrawDart(m, canvas);
      break;
    case skills::Fx::BRUSH:
      DrawBrush(m, canvas);
      break;
    case skills::Fx::CUT:
      DrawCut(m, canvas);
      break;
    case skills::Fx::BURST:
      DrawBurst(m, canvas);
      break;
    case skills::Fx::SCATTER:
      DrawScatter(m, canvas);
      break;
    case skills::Fx::PULL:
      DrawPull(m, canvas);
      break;
    case skills::Fx::WHIRL:
      DrawWhirl(m, canvas);
      break;
    case skills::Fx::WIND:
      DrawWind(m, canvas);
      break;
    case skills::Fx::SHOCK:
      DrawShock(m, canvas);
      break;
    case skills::Fx::PUFFS:
      DrawPuffs(m, canvas);
      break;
    case skills::Fx::LANCE:
      DrawLance(m, canvas);
      break;
    case skills::Fx::FLAMES:
      DrawFlames(m, canvas);
      break;
    case skills::Fx::FRACTURE:
      DrawFracture(m, canvas);
      break;
    case skills::Fx::SNOWFLAKE:
      DrawSnowflake(m, canvas);
      break;
    case skills::Fx::FIREBIRD:
      DrawFirebird(m, canvas);
      break;
    case skills::Fx::LIGHTNING:
      DrawLightning(m, canvas);
      break;
    case skills::Fx::ROOTS:
      DrawRoots(m, canvas);
      break;
    case skills::Fx::RIFT:
      DrawRift(m, canvas);
      break;
    case skills::Fx::MOON:
      DrawMoon(m, canvas);
      break;
    case skills::Fx::LETTER:
      DrawLetter(m, canvas);
      break;
    case skills::Fx::HOLE:
      DrawVoid(m, canvas);
      break;
    case skills::Fx::PACKET:
      DrawPacket(m, canvas);
      break;
    case skills::Fx::BLOOM:
      DrawBloom(m, canvas);
      break;
    case skills::Fx::POLYGON:
      DrawPolygon(m, canvas);
      break;
    case skills::Fx::ROSE:
      DrawRose(m, canvas);
      break;
    case skills::Fx::INRUSH:
      DrawInrush(m, canvas);
      break;
    case skills::Fx::FIREBALL:
      DrawFireball(m, canvas);
      break;
    case skills::Fx::HURL:
      DrawHurl(m, canvas);
      break;
    case skills::Fx::SCORCH:
      DrawScorch(m, canvas);
      break;
    case skills::Fx::SHELL:
      DrawShell(m, canvas);
      break;
    case skills::Fx::GEODE:
      DrawGeode(m, canvas);
      break;
    default:
      break;
  }
}

}  // namespace nanommo
