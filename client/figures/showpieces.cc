#include "client/figures/showpieces.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/growth.h"
#include "client/render/triangles.h"
#include "client/scenery/ground.h"
#include "common/content/glyphs.h"

namespace nanommo {

namespace {

constexpr Vector3 kUp{0.0f, 1.0f, 0.0f};
constexpr float kGoldenAngle = 2.39996f;

Vector3 Along(Vector3 from, Vector3 way, float by) {
  return Vector3Add(from, Vector3Scale(way, by));
}

/// A point in the plane that faces the camera.
Vector3 OnScreen(const Canvas& canvas, Vector3 middle, float x, float y) {
  return Along(Along(middle, canvas.right, x), canvas.up, y);
}

Color Lit(Color color, float by) {
  const auto channel = [by](unsigned char c) {
    return static_cast<unsigned char>(
        std::clamp(static_cast<float>(c) * by, 0.0f, 255.0f));
  };
  return {channel(color.r), channel(color.g), channel(color.b), color.a};
}

/// A piece of ground that has broken loose, as a corner of its rim has it.
struct Slab {
  std::array<Vector3, 4> top;
  float thick = 0.2f;
};

void AddSlab(Canvas& canvas, const Slab& slab, Color turf, Color earth,
             float glow) {
  std::array<Vector3, 4> under;
  Vector3 middle{};
  for (const Vector3& corner : slab.top) {
    middle = Vector3Add(middle, Vector3Scale(corner, 0.25f));
  }
  const Vector3 up = FaceNormal(slab.top[0], slab.top[1], slab.top[2]);
  for (std::size_t i = 0; i < 4; ++i) {
    // It tapers underneath, as a clod does.
    under[i] = Vector3Lerp(Along(slab.top[i], up, -slab.thick),
                           Along(middle, up, -slab.thick), 0.35f);
  }
  canvas.pieces.Add(slab.top[0], slab.top[1], slab.top[2], turf);
  canvas.pieces.Add(slab.top[0], slab.top[2], slab.top[3], turf);
  const Color deep = ColorLerp(earth, BLACK, 0.35f);
  for (std::size_t i = 0; i < 4; ++i) {
    const std::size_t j = (i + 1) % 4;
    canvas.pieces.Add({slab.top[i], under[i], slab.top[j]},
                      {earth, deep, earth}, {.glow = glow});
    canvas.pieces.Add({slab.top[j], under[i], under[j]}, {earth, deep, deep},
                      {.glow = glow});
  }
}

/// The unit ball that the moon is cut from, in a face for each of 80.
const std::vector<std::array<Vector3, 3>>& Ball() {
  static const auto* const kBall = [] {
    constexpr float kGolden = 1.618034f;
    std::array<Vector3, 12> corners = {
        Vector3{-1, kGolden, 0}, {1, kGolden, 0},   {-1, -kGolden, 0},
        {1, -kGolden, 0},        {0, -1, kGolden},  {0, 1, kGolden},
        {0, -1, -kGolden},       {0, 1, -kGolden},  {kGolden, 0, -1},
        {kGolden, 0, 1},         {-kGolden, 0, -1}, {-kGolden, 0, 1}};
    constexpr std::array<std::array<int, 3>, 20> kFaces = {{
        {0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
        {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
        {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
        {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1},
    }};
    auto* ball = new std::vector<std::array<Vector3, 3>>();
    for (const auto& [i, j, k] : kFaces) {
      const Vector3 a = Vector3Normalize(corners[i]);
      const Vector3 b = Vector3Normalize(corners[j]);
      const Vector3 c = Vector3Normalize(corners[k]);
      const Vector3 ab = Vector3Normalize(Vector3Add(a, b));
      const Vector3 bc = Vector3Normalize(Vector3Add(b, c));
      const Vector3 ca = Vector3Normalize(Vector3Add(c, a));
      ball->push_back({a, ab, ca});
      ball->push_back({ab, b, bc});
      ball->push_back({ca, bc, c});
      ball->push_back({ab, bc, ca});
    }
    return ball;
  }();
  return *kBall;
}

/// What's left of a face on the side of the plane that the way points to.
std::vector<Vector3> Clip(const std::array<Vector3, 3>& face, Vector3 way) {
  std::vector<Vector3> kept;
  for (int i = 0; i < 3; ++i) {
    const Vector3& a = face[i];
    const Vector3& b = face[(i + 1) % 3];
    const float da = Vector3DotProduct(a, way);
    const float db = Vector3DotProduct(b, way);
    if (da >= 0.0f) {
      kept.push_back(a);
    }
    if ((da >= 0.0f) != (db >= 0.0f)) {
      kept.push_back(Vector3Lerp(a, b, da / (da - db)));
    }
  }
  return kept;
}

/// A glyph's strokes, in two where the pen turns sharply.
std::vector<GlyphStroke> Penned(const std::vector<GlyphStroke>& glyph) {
  constexpr float kSharp = 0.75f;
  std::vector<GlyphStroke> strokes;
  for (const GlyphStroke& stroke : glyph) {
    GlyphStroke now{stroke.front()};
    for (std::size_t i = 1; i < stroke.size(); ++i) {
      now.push_back(stroke[i]);
      if (i + 1 == stroke.size()) {
        break;
      }
      const Vector2 in = Vector2Normalize(
          {stroke[i].x - stroke[i - 1].x, stroke[i].y - stroke[i - 1].y});
      const Vector2 out = Vector2Normalize(
          {stroke[i + 1].x - stroke[i].x, stroke[i + 1].y - stroke[i].y});
      if (Vector2DotProduct(in, out) < kSharp) {
        strokes.push_back(std::move(now));
        now = {stroke[i]};
      }
    }
    strokes.push_back(std::move(now));
  }
  return strokes;
}

float LengthOf(const GlyphStroke& stroke) {
  float length = 0.0f;
  for (std::size_t i = 1; i < stroke.size(); ++i) {
    length += std::hypot(stroke[i].x - stroke[i - 1].x,
                         stroke[i].y - stroke[i - 1].y);
  }
  return length;
}

/// How far a pen has got, from 0 to 1, with a part of the way before each blow.
float PenAt(const Moment& m, float quick) {
  if (m.blows.empty()) {
    return m.Done();
  }
  const auto count = static_cast<float>(m.blows.size());
  float pen = 0.0f;
  for (const float blow : m.blows) {
    pen +=
        EaseOut(std::clamp((m.now - blow + quick) / quick, 0.0f, 1.0f)) / count;
  }
  return pen;
}

}  // namespace

void DrawFracture(const Moment& m, Canvas& canvas) {
  constexpr float kBreak = 0.09f;
  const float reach = m.fx.size();
  const Fracture fracture =
      Crack(m.Seed(), static_cast<int>(m.fx.count()), reach);
  const float grown = EaseOut(std::min(m.age / kBreak, 1.0f));
  const float life = m.span + m.stay;
  const float hot = 1.0f - Smooth(m.age / m.span);
  const float gone = m.Gone();
  const Color hottest = m.Main();
  const Color coolest =
      m.fx.shades_size() > 0 ? m.Shade(0) : Lit(hottest, 0.4f);
  const Color glow = ColorLerp(coolest, hottest, std::sqrt(hot));
  std::vector<Vector3> line;
  const auto run = [&](std::span<const Vector2> corners) {
    line.clear();
    for (std::size_t i = 0; i < corners.size(); ++i) {
      if (i > 0) {
        line.push_back(OnGround(
            canvas.terrain, m.at,
            Vector2Scale(Vector2Add(corners[i - 1], corners[i]), 0.5f), 0.07f));
      }
      line.push_back(OnGround(canvas.terrain, m.at, corners[i], 0.07f));
    }
  };
  Paint paint{
      .wide = 0.085f * reach,
      .color = glow,
      // Seams filled with gold keep their shine, and lava cools.
      .bright = (m.fx.up() > 0.0f ? 0.35f + 1.25f * hot : 0.95f + 0.3f * hot) *
                m.calm,
      .swell = 0.18f,
      .to = grown,
      .left = 1.0f - gone,
      .flat = true};
  for (int i = 0; i < fracture.spokes; ++i) {
    std::array<Vector2, Fracture::kRings + 1> spoke{};
    for (int k = 0; k < Fracture::kRings; ++k) {
      spoke[k + 1] = fracture.At(i, k);
    }
    run(spoke);
    paint.seed = m.Random(static_cast<uint32_t>(i), 0);
    PaintLine(canvas, line, paint);
  }
  paint.wide *= 0.5f;
  paint.swell = 0.5f;
  for (int i = 0; i < fracture.spokes; ++i) {
    for (int k = 0; k + 1 < Fracture::kRings; ++k) {
      const auto cell = static_cast<uint32_t>(i * Fracture::kRings + k);
      if (m.Random(cell, 1) > 0.65f) {
        continue;
      }
      const std::array<Vector2, 2> across = {fracture.At(i, k),
                                             fracture.At(i + 1, k)};
      run(across);
      paint.to = std::clamp(
          (m.age - kBreak * static_cast<float>(k + 1) / 4.0f) / 0.06f, 0.0f,
          1.0f);
      PaintLine(canvas, line, paint);
    }
  }
  const float high = m.fx.up();
  if (high <= 0.0f || !canvas.look || m.many < 0.3f) {
    return;
  }
  const Color earth = EarthOf(*canvas.look);
  for (int i = 0; i < fracture.spokes; ++i) {
    for (int k = 0; k + 1 < Fracture::kRings; ++k) {
      const auto cell = static_cast<uint32_t>(i * Fracture::kRings + k);
      if (m.Random(cell, 2) > 0.72f) {
        continue;
      }
      const std::array<Vector2, 4> flat = {
          fracture.At(i, k), fracture.At(i, k + 1), fracture.At(i + 1, k + 1),
          fracture.At(i + 1, k)};
      const Vector2 middle =
          Vector2Scale(Vector2Add(Vector2Add(flat[0], flat[1]),
                                  Vector2Add(flat[2], flat[3])),
                       0.25f);
      const float far = Vector2Length(middle);
      const float t = m.age - 0.12f * far / reach;
      if (t < 0.0f) {
        continue;
      }
      // Up at once and a little too far, and then the ground takes it back.
      const float back =
          Smooth((t / life - 0.3f - 0.32f * m.Random(cell, 3)) / 0.36f);
      const float stands = Overshoot(std::min(t / 0.17f, 1.0f)) * (1.0f - back);
      const float tilt = (30.0f + 26.0f * m.Random(cell, 4)) * DEG2RAD *
                         (1.15f - 0.5f * far / reach) * stands;
      const float hop = 0.35f * high * std::sin(PI * std::min(t / 0.3f, 1.0f)) *
                            (0.5f + m.Random(cell, 5)) +
                        0.16f * high * stands;
      const float sunk = -0.22f * back;
      if (back >= 1.0f) {
        continue;
      }
      const Vector2 out = Vector2Normalize(middle);
      const Vector3 hinge = OnGround(canvas.terrain, m.at,
                                     Vector2Lerp(flat[1], flat[2], 0.5f), 0.0f);
      const Vector3 axis{out.y, 0.0f, -out.x};
      Slab slab{.top = {}, .thick = high * (0.55f + 0.4f * m.Random(cell, 6))};
      for (std::size_t c = 0; c < 4; ++c) {
        const Vector2 shrunk = Vector2Lerp(flat[c], middle, 0.1f);
        const Vector3 at = OnGround(canvas.terrain, m.at, shrunk, 0.03f);
        const Vector3 arm =
            Vector3RotateByAxisAngle(Vector3Subtract(at, hinge), axis, tilt);
        slab.top[c] = Vector3Add(hinge, arm);
        slab.top[c].y += hop + sunk;
      }
      const Vector3 over = OnGround(canvas.terrain, m.at, middle, 0.0f);
      const Color turf =
          Lit(PatchyGroundColor(canvas.terrain, *canvas.look, over, 1.0f),
              0.76f + 0.18f * m.Random(cell, 7));
      AddSlab(canvas, slab, turf, ColorLerp(earth, glow, 0.35f * hot),
              0.3f * hot);
    }
  }
}

void DrawSnowflake(const Moment& m, Canvas& canvas) {
  constexpr float kGrow = 0.26f;
  const float reach = m.fx.size();
  const std::vector<Twig> flake = GrowSnowflake(m.Seed(), reach);
  const float front = 1.12f * EaseOut(std::min(m.age / kGrow, 1.0f));
  const float gone = m.Gone();
  const Color pale = m.Main();
  const Color deep = m.fx.shades_size() > 0 ? m.Shade(0) : Lit(pale, 0.5f);
  // A sheet of rime under it, as far as it has got.
  constexpr int kSides = 36;
  canvas.strokes.Use({.style = Strokes::Style::kFrost,
                      .bright = 1.1f * m.calm,
                      .cover = 0.85f,
                      .seed = m.Random(0, 0)});
  constexpr std::array<float, 4> kRings = {0.0f, 0.4f, 0.75f, 1.05f};
  const float rime = std::min(front, 1.0f);
  for (std::size_t k = 1; k < kRings.size(); ++k) {
    for (int i = 0; i < kSides; ++i) {
      const auto corner = [&](float share, int j) {
        const float turn = 2.0f * PI * static_cast<float>(j) / kSides;
        const float far = share * reach * rime;
        const Vector2 off{far * std::sin(turn), far * std::cos(turn)};
        const float left =
            std::clamp(1.25f - 1.15f * share, 0.0f, 1.0f) * (1.0f - gone);
        return Strokes::Corner{OnGround(canvas.terrain, m.at, off, 0.05f),
                               off.x, off.y, Fade(pale, left)};
      };
      canvas.strokes.Quad(corner(kRings[k - 1], i),
                          corner(kRings[k - 1], i + 1), corner(kRings[k], i),
                          corner(kRings[k], i + 1));
    }
  }
  const float glint = std::fmod(m.age * 1.1f, 1.6f);
  uint32_t i = 0;
  for (const Twig& twig : flake) {
    ++i;
    if (front <= twig.starts) {
      continue;
    }
    const float shown = std::min(
        (front - twig.starts) / std::max(twig.ends - twig.starts, 0.01f), 1.0f);
    const Vector2 end = Vector2Lerp(twig.from, twig.to, shown);
    const std::array<Vector3, 3> line = {
        OnGround(canvas.terrain, m.at, twig.from, 0.08f),
        OnGround(canvas.terrain, m.at, Vector2Lerp(twig.from, end, 0.5f),
                 0.08f),
        OnGround(canvas.terrain, m.at, end, 0.08f)};
    const Vector3 side = Vector3Normalize(
        Vector3CrossProduct(Vector3Subtract(line[2], line[0]), kUp));
    // A gleam runs out along the arms from time to time.
    const float gleam = std::max(
        0.0f, 1.0f - 6.0f * std::abs(glint - 0.5f * (twig.starts + twig.ends)));
    canvas.strokes.Use({.style = Strokes::Style::kBrush,
                        .bright = (0.95f + 0.7f * gleam) * m.calm,
                        .cover = 1.0f,
                        .seed = m.Random(i, 1)});
    std::array<Strokes::Rib, 3> ribs;
    for (std::size_t j = 0; j < 3; ++j) {
      const float share = 0.5f * static_cast<float>(j) * shown;
      const float wide =
          0.036f * reach *
          std::max(std::lerp(twig.wide_from, twig.wide_to, share), 0.06f);
      ribs[j] = {.at = line[j],
                 .side = Vector3Scale(side, wide),
                 .along = static_cast<float>(j) * 0.3f,
                 .color = Fade(pale, 1.0f - gone)};
    }
    canvas.strokes.Strip(ribs);
    // Ice stands along the arms and at the ends of what branches off them.
    const int stands = twig.depth == 0 ? 2 : 1;
    if (twig.depth == 2 && m.many < 0.8f) {
      continue;
    }
    for (int k = 0; k < stands; ++k) {
      const auto one = i * 4u + static_cast<uint32_t>(k);
      const float on =
          twig.depth == 0 ? 0.5f * static_cast<float>(k + 1) : 0.85f;
      const Vector2 at = Vector2Lerp(twig.from, twig.to, on);
      const float far = Vector2Length(at) / reach;
      const float when = std::lerp(twig.starts, twig.ends, on);
      const float t =
          (front - when) * kGrow / 1.12f * 1.6f + std::max(m.age - kGrow, 0.0f);
      if (far < 0.24f || t <= 0.0f) {
        continue;
      }
      const float crumbles =
          std::clamp(1.7f * gone - 0.7f * (1.0f - far), 0.0f, 1.0f);
      const float tall = (twig.depth == 0   ? std::lerp(1.35f, 0.5f, far)
                          : twig.depth == 1 ? 0.62f
                                            : 0.3f) *
                         (0.75f + 0.5f * m.Random(one, 2)) * reach / 4.0f *
                         Overshoot(std::min(t / 0.15f, 1.0f));
      const float wide = (twig.depth == 2 ? 0.12f : 0.16f + 0.1f * tall) *
                         (0.8f + 0.5f * m.Random(one, 3));
      const Vector2 out = Vector2Normalize(at);
      const float lean = 0.25f + 0.35f * m.Random(one, 4);
      const float aside = 0.5f * (m.Random(one, 5) - 0.5f);
      const Vector3 way = Vector3Normalize(
          {lean * out.x - aside * out.y, 1.0f, lean * out.y + aside * out.x});
      const Vector3 turned = Vector3Normalize(
          Vector3CrossProduct(way, {std::cos(6.0f * m.Random(one, 6)), 0.0f,
                                    std::sin(6.0f * m.Random(one, 6))}));
      canvas.pieces.Add(Pieces::Shape::kCrystal,
                        Laid(OnGround(canvas.terrain, m.at, at, -0.05f), turned,
                             way, {wide, tall, wide}),
                        deep, pale,
                        {.glow = 0.1f + 0.3f * gleam,
                         .gloss = 1.0f,
                         .left = 1.0f - crumbles});
    }
  }
}

void DrawFirebird(const Moment& m, Canvas& canvas) {
  constexpr int kFeathers = 9;
  constexpr int kSteps = 7;
  const float u = std::min(m.age / m.span, 1.0f);
  const float gone = m.Gone();
  const float flown = 1.0f - (1.0f - u) * (1.0f - u);
  const Vector3 ahead = AheadOf(m.yaw);
  const Vector3 right = RightOf(m.yaw);
  const float open = Smooth(u / 0.5f);
  // Half as wide as the skill reaches to its sides.
  const float span = m.fx.size() * 0.5f * (0.16f + 0.84f * open);
  Vector3 body = OnGround(canvas.terrain, m.at,
                          {ahead.x * (0.7f + m.fx.size() * flown),
                           ahead.z * (0.7f + m.fx.size() * flown)},
                          1.15f + 0.35f * std::sin(PI * u) + 0.9f * gone);
  // It rears up, which shows its wings to who's behind it.
  constexpr float kRears = 38.0f * DEG2RAD;
  const Vector3 nose = Vector3Add(Vector3Scale(ahead, std::cos(kRears)),
                                  Vector3Scale(kUp, std::sin(kRears)));
  const Vector3 back = Vector3Subtract(Vector3Scale(kUp, std::cos(kRears)),
                                       Vector3Scale(ahead, std::sin(kRears)));
  // Up as it leaves the blade, down as it strikes, and then it glides.
  const float beat = u < 0.55f
                         ? std::lerp(1.05f, -0.28f, Smooth(u / 0.55f))
                         : std::lerp(-0.28f, 0.3f, Smooth((u - 0.55f) / 0.45f));
  const float left =
      std::clamp(m.age / 0.06f, 0.0f, 1.0f) * (1.0f - Smooth(gone * 1.1f));
  const Color gold = m.Main();
  const Color red = m.fx.shades_size() > 0 ? m.Shade(0) : Lit(gold, 0.6f);
  const Strokes::How fire{.style = Strokes::Style::kFlame,
                          .bright = 1.15f * m.calm,
                          .cover = 1.0f,
                          .seed = m.Random(0, 0)};
  const auto wing = [&](float side, float s) {
    const float lift = beat * (0.45f + 0.75f * s);
    const float out = span * s;
    Vector3 at = Along(body, right, side * (0.12f + out * std::cos(lift)));
    at = Along(at, back, out * std::sin(lift));
    return Along(at, nose,
                 span * (0.34f * std::sin(PI * 0.62f * s) - 0.3f * s * s));
  };
  for (const float side : {-1.0f, 1.0f}) {
    canvas.strokes.Use(fire);
    for (int f = 0; f < kFeathers; ++f) {
      const auto i = static_cast<uint32_t>(f + (side > 0.0f ? 20 : 0));
      const float s = 0.12f + 0.88f * static_cast<float>(f) / (kFeathers - 1);
      const Vector3 root = wing(side, s);
      const float fan = std::pow(s, 1.5f);
      const Vector3 out = Vector3Normalize(Vector3Subtract(
          wing(side, s), wing(side, std::max(s - 0.12f, 0.0f))));
      const Vector3 way =
          Vector3Normalize(Vector3Add(Vector3Scale(nose, -1.0f + 0.62f * fan),
                                      Vector3Scale(out, 0.18f + 1.0f * fan)));
      const float length = span * (0.42f + 0.36f * s) *
                           (0.9f + 0.2f * m.Random(i, 1)) *
                           (0.5f + 0.5f * open);
      const float wide = 0.105f * span * (1.0f + 0.25f * s) + 0.03f;
      std::array<Strokes::Rib, kSteps + 1> ribs;
      for (int j = 0; j <= kSteps; ++j) {
        const float along = static_cast<float>(j) / kSteps;
        const float trail =
            -0.16f * along * along * length * std::sin(5.0f * m.age + 2.0f * s);
        Vector3 at = Along(root, way, length * along);
        at = Along(at, back, trail);
        const Vector3 across = Vector3Normalize(
            Vector3CrossProduct(way, Vector3Subtract(canvas.eye, at)));
        const float full = std::pow(1.0f - along, 0.55f) *
                           std::min(0.55f + 2.5f * along, 1.0f);
        ribs[j] = {
            .at = at,
            .side = Vector3Scale(across, wide * full),
            .along = 1.6f * along * length - 3.0f * m.age + 3.0f * s,
            .color = Fade(ColorLerp(gold, red, std::min(1.3f * along, 1.0f)),
                          left * (1.0f - 0.42f * along))};
      }
      canvas.strokes.Strip(ribs);
    }
    // The arm of the wing, over the roots of its feathers.
    std::array<Vector3, 9> arm;
    for (std::size_t j = 0; j < arm.size(); ++j) {
      arm[j] = wing(side, static_cast<float>(j) / 8.0f);
    }
    PaintLine(canvas, arm,
              {.style = Strokes::Style::kFlame,
               .wide = 0.2f * span,
               .color = gold,
               .bright = 1.2f * m.calm,
               .seed = m.Random(1, 0),
               .swell = 0.35f,
               .left = left,
               .flow = -2.0f * m.age});
  }
  // From the beak down to the streamers of its tail.
  std::array<Vector3, 8> trunk;
  for (std::size_t j = 0; j < trunk.size(); ++j) {
    const float along = static_cast<float>(j) / 7.0f;
    trunk[j] = Along(Along(body, nose, span * (0.42f - 0.85f * along)), back,
                     0.1f * span * std::sin(PI * along));
  }
  PaintLine(canvas, trunk,
            {.style = Strokes::Style::kFlame,
             .wide = 0.26f * span,
             .color = gold,
             .bright = 1.3f * m.calm,
             .seed = m.Random(2, 0),
             .swell = 0.45f,
             .left = std::min(1.25f * left, 1.0f),
             .flow = -1.5f * m.age});
  for (int t = -1; t <= 1; ++t) {
    std::array<Vector3, 12> tail;
    for (std::size_t j = 0; j < tail.size(); ++j) {
      const float along = static_cast<float>(j) / 11.0f;
      const float wave =
          0.2f * along *
          std::sin(4.5f * along - 8.0f * m.age + 1.3f * static_cast<float>(t));
      Vector3 at = Along(trunk.back(), nose, -1.05f * span * open * along);
      at = Along(at, right,
                 span * open * (0.24f * static_cast<float>(t) * along + wave));
      tail[j] = Along(at, kUp, -0.25f * along * along * span * 0.4f);
    }
    PaintLine(canvas, tail,
              {.style = Strokes::Style::kFlame,
               .wide = 0.13f * span,
               .color = ColorLerp(gold, red, 0.5f),
               .bright = 1.15f * m.calm,
               .seed = m.Random(static_cast<uint32_t>(t + 4), 0),
               .swell = 0.72f,
               .left = 0.95f * left,
               .flow = -3.0f * m.age});
  }
}

void DrawLightning(const Moment& m, Canvas& canvas) {
  // Feelers come down first, and the stroke goes through the one that lands.
  constexpr float kFeel = 0.1f;
  constexpr float kAgain = 0.19f;
  const float high = m.fx.size() > 0.0f ? m.fx.size() : 12.0f;
  const Vector3 sky =
      Vector3Add(m.at, {0.35f * high * (m.Random(0, 0) - 0.5f), high,
                        0.35f * high * (m.Random(0, 1) - 0.5f)});
  const float thick = std::min(0.25f + 0.07f * high, 1.0f);
  const std::vector<Bough> boughs = GrowLightning(m.Seed(), sky, m.at);
  const float t = m.age - kFeel;
  const float stroke =
      t < 0.0f ? 0.0f : std::exp(-std::max(t - 0.03f, 0.0f) / 0.1f);
  const float again =
      t < kAgain ? 0.0f : 0.5f * std::exp(-(t - kAgain) / 0.12f);
  const float bright = std::max(stroke, again);
  const float felt = std::ceil(4.0f * std::max(m.age, 0.0f) / kFeel) / 4.0f;
  const Color color = m.Main();
  for (const Bough& bough : boughs) {
    const Vector3 way = Vector3Subtract(bough.to, bough.from);
    const Vector3 side = Vector3Normalize(
        Vector3CrossProduct(way, Vector3Subtract(canvas.eye, bough.from)));
    float left = 0.0f;
    float wide = 0.0f;
    if (t < 0.0f) {
      left = bough.starts < felt ? 0.4f : 0.0f;
      wide = 0.09f * thick * (0.5f + 0.5f * bough.wide);
    } else {
      // What branches off goes out sooner than the way down.
      left = bough.depth == 0 ? bright : bright * bright * 0.9f;
      wide = 0.42f * thick * (0.3f + 0.7f * bough.wide) * (0.5f + 0.5f * left);
    }
    if (left < 0.02f) {
      continue;
    }
    canvas.strokes.Use({.style = Strokes::Style::kSpark,
                        .bright = 1.5f * m.calm,
                        .cover = 0.9f,
                        .seed = 0.0f});
    const Vector3 lap = Vector3Scale(way, 0.03f);
    canvas.strokes.Strip(
        std::array<Strokes::Rib, 2>{{{.at = Vector3Subtract(bough.from, lap),
                                      .side = Vector3Scale(side, wide),
                                      .color = Fade(color, left)},
                                     {.at = Vector3Add(bough.to, lap),
                                      .side = Vector3Scale(side, wide),
                                      .color = Fade(color, left)}}});
  }
  // The channel comes apart into beads, which sink and go out one by one.
  const float beads = t - 0.12f;
  const float life = m.span + m.stay - kFeel - 0.12f;
  if (beads < 0.0f || life <= 0.0f || high < 5.0f) {
    return;
  }
  uint32_t i = 0;
  for (const Bough& bough : boughs) {
    if (bough.depth > 1) {
      continue;
    }
    for (const float share : {0.25f, 0.75f}) {
      ++i;
      const float mine = life * (0.35f + 0.65f * m.Random(i, 2));
      if (beads > mine || m.Random(i, 3) > m.many ||
          (bough.depth == 1 && m.Random(i, 4) > 0.5f)) {
        continue;
      }
      const float u = beads / mine;
      Vector3 at = Vector3Lerp(bough.from, bough.to, share);
      at.y -= 0.9f * beads * beads * (0.5f + m.Random(i, 5));
      at.x += 0.25f * std::sin(2.0f * beads + 9.0f * share) * beads;
      const float size = (0.09f + 0.09f * m.Random(i, 6)) * (1.0f - 0.6f * u);
      canvas.strokes.Use({.style = Strokes::Style::kSoft,
                          .bright = 1.4f * m.calm,
                          .cover = 1.0f,
                          .seed = 0.0f});
      canvas.strokes.Sheet(at, Vector3Scale(canvas.right, size),
                           Vector3Scale(canvas.up, size),
                           Fade(color, std::pow(1.0f - u, 0.8f)));
    }
  }
}

void DrawRoots(const Moment& m, Canvas& canvas) {
  constexpr float kGrow = 0.07f;
  const float reach = m.fx.size();
  const std::vector<Twig> roots = GrowRoots(m.Seed(), reach);
  const float front = 1.05f * EaseOut(std::min(m.age / kGrow, 1.0f));
  const float hot = 1.0f - Smooth(m.age / m.span);
  const float gone = m.Gone();
  const Color burnt = m.fx.shades_size() > 0 ? m.Shade(0) : BLACK;
  const Color glow = ColorLerp(burnt, m.Main(), std::sqrt(hot));
  canvas.strokes.Use({.style = Strokes::Style::kBrush,
                      .bright = (0.3f + 1.2f * hot) * m.calm,
                      .cover = 1.0f,
                      .seed = m.Random(0, 0)});
  float along = 0.0f;
  for (const Twig& twig : roots) {
    if (front <= twig.starts || (twig.depth > 1 && m.many < 0.6f)) {
      continue;
    }
    const Vector3 from = OnGround(canvas.terrain, m.at, twig.from, 0.07f);
    const Vector3 to = OnGround(canvas.terrain, m.at, twig.to, 0.07f);
    const Vector3 side =
        Vector3Normalize(Vector3CrossProduct(Vector3Subtract(to, from), kUp));
    const float far = Vector2Length(twig.from) / reach;
    const float left =
        std::clamp(1.0f - gone * (0.8f + 0.7f * far), 0.0f, 1.0f);
    const float wide = 0.036f * reach;
    canvas.strokes.Strip(std::array<Strokes::Rib, 2>{
        {{.at = from,
          .side = Vector3Scale(side, wide * twig.wide_from + 0.012f),
          .along = along,
          .color = Fade(glow, left)},
         {.at = to,
          .side = Vector3Scale(side, wide * twig.wide_to + 0.012f),
          .along = along + 0.3f,
          .color = Fade(glow, left)}}});
    along += 0.3f;
  }
}

void DrawRift(const Moment& m, Canvas& canvas) {
  constexpr int kSteps = 36;
  constexpr float kOpen = 0.12f;
  const float gone = m.Gone();
  const float open = Overshoot(std::min(m.age / kOpen, 1.0f)) *
                     (1.0f + 0.05f * std::sin(5.0f * m.age)) *
                     (1.0f - EaseIn(gone));
  const float slant = m.fx.angle() * DEG2RAD;
  const Vector3 along = Vector3Add(Vector3Scale(canvas.right, std::cos(slant)),
                                   Vector3Scale(kUp, std::sin(slant)));
  const Vector3 across = Vector3Normalize(
      Vector3CrossProduct(along, Vector3Subtract(canvas.eye, m.at)));
  const float length = m.fx.size();
  const float drawn = EaseOut(std::min(m.age / 0.06f, 1.0f));
  std::array<Strokes::Rib, kSteps + 1> ribs;
  for (int i = 0; i <= kSteps; ++i) {
    const float u = static_cast<float>(i) / kSteps;
    const float wave =
        0.045f * length * std::sin(PI * u) *
            std::sin(7.0f * u + 6.0f * m.Random(0, 0)) +
        0.012f * length * (m.Random(static_cast<uint32_t>(i), 3) - 0.5f);
    // It closes from its top down, as if zipped.
    const float zipped = std::clamp(
        1.0f - 2.2f * std::max(u - 1.0f + 1.4f * gone, 0.0f), 0.0f, 1.0f);
    // Its lips are torn, and not cut.
    const auto tooth = static_cast<uint32_t>(i);
    const float full =
        std::pow(std::sin(PI * u), 1.1f) * (0.72f + 0.5f * m.Random(tooth, 1));
    ribs[i] = {
        .at = Along(Along(m.at, along, length * drawn * (u - 0.5f)), across,
                    wave),
        .side = Vector3Scale(
            across, std::max(0.13f * length * full * open * zipped, 0.003f)),
        .along = length * u,
        .color = Fade(m.Main(), std::min(1.0f, 3.0f * (1.0f - gone)))};
  }
  canvas.strokes.Use({.style = Strokes::Style::kRift,
                      .bright = 1.5f * m.calm,
                      .cover = 1.0f,
                      .seed = m.Random(0, 2)});
  canvas.strokes.Strip(ribs);
}

void DrawMoon(const Moment& m, Canvas& canvas) {
  const float radius = m.fx.size();
  const float waxed = std::min(m.age / m.span, 1.0f);
  const float gone = m.Gone();
  const float since = std::max(m.age - m.span, 0.0f);
  Vector3 middle = m.at;
  middle.y += (Smooth(waxed / 0.75f) - 1.0f) * (m.fx.up() + 0.4f * radius);
  const Vector3 eyeward = Vector3Normalize(Vector3Subtract(canvas.eye, middle));
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(kUp, eyeward));
  // The sun goes round from behind it, as over a month.
  const float phase = PI * (1.0f - Smooth(waxed * 1.05f));
  const Vector3 sun = Vector3Add(Vector3Scale(eyeward, std::cos(phase)),
                                 Vector3Scale(right, std::sin(phase)));
  const float slant = m.fx.angle() * DEG2RAD;
  const Vector3 along = Vector3Add(Vector3Scale(canvas.right, std::cos(slant)),
                                   Vector3Scale(canvas.up, std::sin(slant)));
  const Vector3 cut = Vector3Normalize(Vector3CrossProduct(along, eyeward));
  const Color pale = m.Main();
  const Color dark = m.fx.shades_size() > 0 ? m.Shade(0) : Lit(pale, 0.2f);
  // The cut hangs for a moment before the halves know of it.
  const float apart = std::max(since - 0.09f, 0.0f);
  const float left = 1.0f - Smooth(std::max(gone - 0.22f, 0.0f) / 0.78f);
  const float turn = 0.6f * m.Random(0, 0) + 0.25f * m.now;
  const bool whole = since <= 0.0f;
  for (const float side : {1.0f, -1.0f}) {
    const Vector3 way = Vector3Scale(cut, side);
    const float slid = 0.55f * radius * EaseOut(std::min(apart / 0.7f, 1.0f));
    Vector3 off = Vector3Scale(along, side * slid);
    off = Vector3Add(
        off, Vector3Scale(way, 0.12f * radius * std::min(apart / 0.2f, 1.0f)));
    off.y += side > 0.0f ? 0.25f * apart : -0.55f * apart * apart;
    const float tips = side * 0.55f * Smooth(apart / 0.9f);
    std::vector<Vector3> rim;
    for (const std::array<Vector3, 3>& face : Ball()) {
      std::array<Vector3, 3> turned = face;
      for (Vector3& corner : turned) {
        corner = Vector3RotateByAxisAngle(corner, kUp, turn);
      }
      const Vector3 normal = Vector3Normalize(
          Vector3Add(Vector3Add(turned[0], turned[1]), turned[2]));
      const std::vector<Vector3> kept =
          whole ? std::vector<Vector3>(turned.begin(), turned.end())
                : Clip(turned, way);
      if (kept.size() < 3) {
        continue;
      }
      const float seas =
          Random(7, 0, static_cast<uint32_t>(&face - Ball().data()), 0);
      const float day =
          std::clamp(2.6f * Vector3DotProduct(normal, sun) + 0.35f, 0.0f, 1.0f);
      // Its seas are a deep blue, and the rest about as pale as bone.
      const Color ground =
          seas < 0.36f ? ColorLerp(pale, Color{104, 116, 186, 255}, 0.6f)
                       : Lit(pale, 0.86f + 0.16f * seas);
      const Color color = ColorLerp(dark, ground, day);
      const auto place = [&](Vector3 corner) {
        const Vector3 tipped = Vector3RotateByAxisAngle(corner, eyeward, tips);
        return Vector3Add(Vector3Add(middle, off),
                          Vector3Scale(tipped, radius));
      };
      // About as bright by day as by night.
      const float shine = std::lerp(0.42f, 0.05f, canvas.daylight);
      const Pieces::How how{.glow = shine * (0.4f + 0.6f * day), .left = left};
      for (std::size_t c = 2; c < kept.size(); ++c) {
        canvas.pieces.Add(place(kept[0]), place(kept[c - 1]), place(kept[c]),
                          color, how);
      }
      if (!whole) {
        for (const Vector3& corner : kept) {
          if (std::abs(Vector3DotProduct(corner, way)) < 1e-3f) {
            rim.push_back(corner);
          }
        }
      }
    }
    // The cut face shines, like the inside of a shell.
    if (rim.size() >= 3) {
      const Vector3 other = Vector3CrossProduct(way, along);
      std::ranges::sort(rim, {}, [&](const Vector3& corner) {
        return std::atan2(Vector3DotProduct(corner, other),
                          Vector3DotProduct(corner, along));
      });
      const auto place = [&](Vector3 corner) {
        return Vector3Add(
            Vector3Add(middle, off),
            Vector3Scale(Vector3RotateByAxisAngle(corner, eyeward, tips),
                         radius));
      };
      for (std::size_t c = 0; c < rim.size(); ++c) {
        canvas.pieces.Add(place({}), place(rim[c]),
                          place(rim[(c + 1) % rim.size()]), Hot(pale, 0.4f),
                          {.glow = 0.45f, .left = left});
      }
    }
    if (whole) {
      break;
    }
  }
  canvas.strokes.Use({.style = Strokes::Style::kSoft,
                      .bright = 0.5f * m.calm,
                      .cover = 0.1f,
                      .seed = 0.0f});
  const float halo = radius * (1.9f + 0.15f * std::sin(3.0f * m.age));
  canvas.strokes.Sheet(
      Along(middle, eyeward, -0.9f * radius), Vector3Scale(canvas.right, halo),
      Vector3Scale(canvas.up, halo), Fade(pale, 0.5f * waxed * (1.0f - gone)));
  if (!whole) {
    std::array<Vector3, 9> line;
    for (std::size_t i = 0; i < line.size(); ++i) {
      line[i] = Along(Along(middle, eyeward, 1.05f * radius), along,
                      radius * (static_cast<float>(i) - 4.0f) * 0.55f);
    }
    const float faded = std::clamp(since / 0.6f, 0.0f, 1.0f);
    PaintLine(canvas, line,
              {.wide = 0.34f * radius * (1.0f - 0.7f * faded),
               .color = pale,
               .bright = 1.5f * m.calm,
               .seed = m.Random(0, 1),
               .swell = 0.6f,
               .to = EaseOut(std::min(since / 0.05f, 1.0f)),
               .left = 1.0f - faded,
               .ahead = 0.4f});
  }
}

void DrawLetter(const Moment& m, Canvas& canvas) {
  constexpr float kQuick = 0.1f;
  const std::vector<GlyphStroke>* glyph = FindGlyph(m.fx.letter());
  if (glyph == nullptr) {
    return;
  }
  const std::vector<GlyphStroke> strokes = Penned(*glyph);
  float whole = 0.0f;
  for (const GlyphStroke& stroke : strokes) {
    whole += LengthOf(stroke);
  }
  const float pen = whole * PenAt(m, kQuick);
  const float gone = m.Gone();
  const float size = m.fx.size();
  const float ahead = m.fx.ahead() > 0.0f ? m.fx.ahead() : 1.2f;
  Vector3 middle = Along(m.feet, AheadOf(m.yaw), ahead);
  middle.y += m.fx.up();
  // Into the target at the end, or it dries where it hangs.
  const bool goes = m.fx.at() == skills::Fx::TARGET;
  const Vector3 into = Vector3Add(m.at, {0.0f, 1.0f - m.fx.up(), 0.0f});
  const float went = goes ? EaseIn(gone) : 0.0f;
  middle = Vector3Lerp(middle, into, went);
  const float scale = size * (1.0f - 0.85f * went) *
                      (1.0f + (goes ? 0.0f : 0.1f * EaseOut(gone)));
  float walked = 0.0f;
  std::vector<Vector3> line;
  for (std::size_t s = 0; s < strokes.size(); ++s) {
    const GlyphStroke& stroke = strokes[s];
    const float length = LengthOf(stroke);
    const float to = std::clamp((pen - walked) / length, 0.0f, 1.0f);
    walked += length;
    if (to <= 0.0f) {
      continue;
    }
    line.clear();
    // A straight stroke bows a little, as a wrist does.
    const float bow =
        0.09f * length * (m.Random(static_cast<uint32_t>(s), 3) - 0.5f);
    const int parts = stroke.size() < 4 ? 10 : 1;
    for (std::size_t i = 1; i < stroke.size(); ++i) {
      const Vector2 way{stroke[i].x - stroke[i - 1].x,
                        stroke[i].y - stroke[i - 1].y};
      const Vector2 across = Vector2Normalize({-way.y, way.x});
      for (int part = i == 1 ? 0 : 1; part <= parts; ++part) {
        const float u = static_cast<float>(part) / static_cast<float>(parts);
        const float out = parts > 1 ? bow * std::sin(PI * u) : 0.0f;
        line.push_back(OnScreen(
            canvas, middle,
            scale * (stroke[i - 1].x + way.x * u + across.x * out),
            scale * (stroke[i - 1].y + way.y * u + across.y * out - 0.5f)));
      }
    }
    // The brush touches down a little early, and leaves with a flick.
    const Vector3 first = Vector3Subtract(line[1], line[0]);
    const Vector3 last = Vector3Subtract(line.back(), line[line.size() - 2]);
    line.front() = Along(line.front(), Vector3Normalize(first), -0.05f * scale);
    line.back() = Along(line.back(), Vector3Normalize(last), 0.09f * scale);
    const auto i = static_cast<uint32_t>(s);
    PaintLine(canvas, line,
              {.wide = (0.15f + 0.03f * m.Random(i, 0)) * scale,
               .color = m.Main(),
               .bright = (1.5f + 0.9f * (to < 1.0f ? 1.0f : 0.0f)) * m.calm,
               .seed = m.Random(i, 1),
               .swell = 0.35f + 0.25f * m.Random(i, 2),
               .full = 0.35f,
               .to = to,
               .left = goes ? 1.0f - 0.5f * went : 1.0f - 1.1f * gone,
               .ahead = goes ? 0.0f : 0.4f});
  }
}

void DrawVoid(const Moment& m, Canvas& canvas) {
  const float gone = m.Gone();
  const float open = Overshoot(Smooth(m.Done())) * (1.0f - EaseIn(gone));
  const float ahead = m.fx.ahead() > 0.0f ? m.fx.ahead() : 1.2f;
  Vector3 middle = Along(m.feet, AheadOf(m.yaw), ahead);
  middle.y += m.fx.up();
  const float radius = m.fx.size() * open;
  if (radius <= 0.01f) {
    return;
  }
  canvas.strokes.Use({.style = Strokes::Style::kVoid,
                      .bright = 1.7f * m.calm,
                      .cover = 1.0f,
                      .seed = std::fmod(0.35f * m.age, 1.0f)});
  canvas.strokes.Sheet(Along(middle, canvas.forward, 0.08f),
                       Vector3Scale(canvas.right, radius),
                       Vector3Scale(canvas.up, radius), m.Main());
}

void DrawPacket(const Moment& m, Canvas& canvas) {
  constexpr int kSteps = 56;
  const float half = 0.5f * m.fx.size();
  const float u = m.Done();
  const float since = std::max(m.age - m.span, 0.0f);
  // It spreads out until it's measured, and is then in one place.
  const float found = EaseOut(std::min(since / 0.06f, 1.0f));
  const float wide = std::lerp(half * (0.22f + 0.36f * u), 0.05f * half, found);
  const float tall =
      std::lerp(0.3f * half, 1.25f * half, found) * (1.0f - Smooth(m.Gone()));
  const float waves = std::lerp(9.0f / half, 0.0f, found);
  std::array<Vector3, kSteps + 1> line;
  std::array<Vector3, kSteps + 1> over;
  for (int i = 0; i <= kSteps; ++i) {
    const float x = half * (2.0f * static_cast<float>(i) / kSteps - 1.0f);
    const float bell = std::exp(-x * x / (wide * wide));
    const float y =
        tall * bell * std::cos(waves * x - 11.0f * m.age * (1.0f - found));
    line[i] = OnScreen(canvas, m.at, x, y);
    over[i] = OnScreen(canvas, m.at, x, tall * bell);
  }
  const float left = std::min(m.age / 0.1f, 1.0f) * (1.0f - m.Gone());
  PaintLine(canvas, line,
            {.wide = 0.05f * half + 0.03f * found,
             .color = m.Main(),
             .bright = 2.0f * m.calm,
             .seed = m.Random(0, 0),
             .swell = 0.5f,
             .from = 0.5f - 0.5f * EaseOut(u),
             .to = 0.5f + 0.5f * EaseOut(u),
             .left = left});
  if (found <= 0.0f) {
    PaintLine(canvas, over,
              {.style = Strokes::Style::kWind,
               .wide = 0.05f * half,
               .color = m.Shade(0),
               .bright = 1.2f * m.calm,
               .cover = 0.6f,
               .seed = m.Random(0, 1),
               .swell = 0.5f,
               .left = 0.7f * left});
  }
}

void DrawBloom(const Moment& m, Canvas& canvas) {
  constexpr int kPetals = 5;
  const int count = m.Count();
  const float gone = m.Gone();
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float share = (static_cast<float>(k) + 0.6f) / count;
    const float t = m.age - m.span * share;
    if (t < 0.0f) {
      continue;
    }
    const float withers = std::clamp(2.0f * gone - (1.0f - share), 0.0f, 1.0f);
    const float grown = Overshoot(std::min(t / 0.28f, 1.0f)) * (1.0f - withers);
    if (grown <= 0.02f) {
      continue;
    }
    const float turn = kGoldenAngle * static_cast<float>(k);
    const float far = 0.42f + (m.fx.size() - 0.42f) * std::sqrt(share);
    const float tall = (0.16f + 0.2f * m.Random(i, 0)) * grown;
    const Vector3 root =
        OnGround(canvas.terrain, m.at,
                 {far * std::sin(turn), far * std::cos(turn)}, 0.0f);
    const Vector3 head = Vector3Add(
        root, {0.06f * std::sin(turn), tall, 0.06f * std::cos(turn)});
    const Color petal = m.Shade(i);
    const float size = (0.15f + 0.09f * m.Random(i, 1)) * grown;
    // Shut as it comes up, and wide open a moment later.
    const float opened = Smooth((t - 0.1f) / 0.35f);
    const float lift = std::lerp(1.35f, 0.3f, opened);
    const float spin = 6.3f * m.Random(i, 2) + 0.8f * (1.0f - opened);
    for (int p = 0; p < kPetals; ++p) {
      const float way = spin + 2.0f * PI * static_cast<float>(p) / kPetals;
      const auto on = [&](float out, float aside, float raise) {
        const float o = out * size;
        const float a = aside * size;
        return Vector3{
            head.x + o * std::cos(lift) * std::sin(way) + a * std::cos(way),
            head.y + o * std::sin(lift) + raise * size,
            head.z + o * std::cos(lift) * std::cos(way) - a * std::sin(way)};
      };
      const Color base = ColorLerp(petal, WHITE, 0.45f);
      const Pieces::How how{.glow = 0.3f};
      canvas.pieces.Add(
          {on(0.0f, 0.0f, 0.0f), on(0.62f, 0.34f, 0.06f), on(1.0f, 0.0f, 0.0f)},
          {base, petal, petal}, how);
      canvas.pieces.Add({on(0.0f, 0.0f, 0.0f), on(1.0f, 0.0f, 0.0f),
                         on(0.62f, -0.34f, 0.06f)},
                        {base, petal, petal}, how);
    }
    canvas.pieces.Add(
        Pieces::Shape::kGem,
        Laid(Vector3Add(head, {0.0f, 0.03f * grown, 0.0f}), {0.0f, 0.0f, 1.0f},
             kUp, {0.45f * size, 0.45f * size, 0.45f * size}),
        {0xF2, 0xB8, 0x30, 0xFF}, {0xFF, 0xE0, 0x70, 0xFF}, {.glow = 0.4f});
    const Color stem = canvas.look ? Lit(canvas.look->grass, 0.75f) : DARKGREEN;
    const Vector3 thick = Vector3Scale(canvas.right, 0.014f);
    canvas.pieces.Add(Vector3Subtract(root, thick), Vector3Add(root, thick),
                      head, stem);
  }
}

void DrawPolygon(const Moment& m, Canvas& canvas) {
  constexpr float kQuick = 0.07f;
  constexpr int kStep = 3;
  const int points = std::max(static_cast<int>(m.fx.count()), 5);
  const std::vector<Vector2> corners = StarPolygon(points, kStep);
  const float gone = m.Gone();
  const float radius = 0.5f * m.fx.size();
  const float turned = 0.35f * (m.Random(0, 0) - 0.5f) + 0.12f * m.age;
  const auto place = [&](Vector2 at) {
    const Vector2 round = Vector2Rotate(Vector2Scale(at, radius), turned);
    return Vector2{round.x, round.y};
  };
  const auto edges = static_cast<int>(corners.size()) - 1;
  for (int e = 0; e < edges; ++e) {
    const auto i = static_cast<uint32_t>(e);
    const float drawn_at = e < static_cast<int>(m.blows.size())
                               ? m.blows[e]
                               : m.now - m.age +
                                     m.span * static_cast<float>(e + 1) /
                                         static_cast<float>(edges);
    const float to =
        EaseOut(std::clamp((m.now - drawn_at + kQuick) / kQuick, 0.0f, 1.0f));
    if (to <= 0.0f) {
      continue;
    }
    const Vector2 a = place(corners[e]);
    const Vector2 b = place(corners[e + 1]);
    const Vector2 out = Vector2Normalize(Vector2Add(a, b));
    const float flung = 1.1f * radius * EaseOut(gone);
    const Vector2 off = Vector2Scale(out, flung);
    std::array<Vector3, 7> line;
    for (std::size_t j = 0; j < line.size(); ++j) {
      // Each cut runs on past its corners.
      const float u = -0.1f + 1.2f * static_cast<float>(j) / 6.0f;
      const Vector2 at = Vector2Add(Vector2Lerp(a, b, u), off);
      line[j] = OnScreen(canvas, m.at, at.x,
                         at.y + 0.02f * radius * std::sin(PI * u));
    }
    const float since = m.now - drawn_at;
    PaintLine(
        canvas, line,
        {.wide = 0.15f * radius * (1.0f - 0.5f * gone),
         .color = m.Main(),
         .bright =
             (1.35f + 1.2f * std::exp(-std::max(since, 0.0f) / 0.08f)) * m.calm,
         .seed = m.Random(i, 1),
         .swell = 0.55f,
         .to = to,
         .left = 1.0f - 1.1f * gone,
         .ahead = 0.4f});
  }
}

void DrawRose(const Moment& m, Canvas& canvas) {
  constexpr int kAcross = 4;
  constexpr int kAlong = 4;
  const int count = m.Count();
  const float gone = m.Gone();
  const Color rim = m.Main();
  const Color heart = m.fx.shades_size() > 0 ? m.Shade(0) : Lit(rim, 0.4f);
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float share = (static_cast<float>(k) + 0.5f) / count;
    // The heart comes first, and the wide petals round it last.
    const float t = m.age - 0.72f * m.span * share;
    if (t < 0.0f) {
      continue;
    }
    const float opened = Overshoot(std::min(t / 0.3f, 1.0f));
    const float turn = kGoldenAngle * static_cast<float>(k) - 3.4f * m.now;
    const float off =
        std::clamp(1.5f * gone - 0.5f * (1.0f - share), 0.0f, 1.0f);
    const float far =
        (0.42f + 0.62f * share) * m.fx.size() / 2.0f * (0.45f + 0.55f * opened);
    const float length = (0.42f + 0.58f * share) * m.fx.size() / 2.0f * opened;
    const float leans =
        std::lerp(0.3f, 1.18f, share) * (0.35f + 0.65f * opened) + 0.5f * off;
    const Vector3 out{std::sin(turn), 0.0f, std::cos(turn)};
    const Vector3 aside{std::cos(turn), 0.0f, -std::sin(turn)};
    Vector3 root = OnGround(canvas.terrain, m.feet, {far * out.x, far * out.z},
                            0.06f + 0.12f * (1.0f - share));
    root = Along(root, out, 2.2f * EaseOut(off));
    root.y += 1.3f * std::sin(0.5f * PI * off) - 0.6f * off * off;
    root.x += 0.6f * off * canvas.wind.x * 0.5f;
    root.z += 0.6f * off * canvas.wind.y * 0.5f;
    const auto on = [&](int a, int b) {
      const float u = static_cast<float>(a) / kAcross * 2.0f - 1.0f;
      const float v = static_cast<float>(b) / kAlong;
      const float wide =
          0.62f * length * std::pow(std::sin(PI * (0.14f + 0.62f * v)), 0.9f);
      // It cups inwards at its sides, and its lip rolls out.
      const float cup = 0.32f * u * u * length * (1.0f - 0.5f * v);
      const float lip = v > 0.7f ? (v - 0.7f) * 1.6f : 0.0f;
      const float lean = leans + lip;
      const float notch =
          b == kAlong ? 0.06f * length * (1.0f - std::abs(u)) : 0.0f;
      const float along = length * v - notch;
      Vector3 at =
          Along(root, out, along * std::sin(lean) - cup * std::cos(lean));
      at.y += along * std::cos(lean) + cup * std::sin(lean) * 0.6f;
      return Along(at, aside, u * wide);
    };
    const float dice = m.Random(i, 0);
    const Pieces::How how{.glow = 0.2f, .gloss = 0.12f, .left = 1.0f - off};
    for (int b = 0; b < kAlong; ++b) {
      const auto shade = [&](int row) {
        return ColorLerp(heart, ColorLerp(rim, WHITE, 0.12f * dice),
                         std::pow(static_cast<float>(row) / kAlong, 0.8f));
      };
      for (int a = 0; a < kAcross; ++a) {
        canvas.pieces.Add({on(a, b), on(a + 1, b), on(a + 1, b + 1)},
                          {shade(b), shade(b), shade(b + 1)}, how);
        canvas.pieces.Add({on(a, b), on(a + 1, b + 1), on(a, b + 1)},
                          {shade(b), shade(b + 1), shade(b + 1)}, how);
      }
    }
  }
}

}  // namespace nanommo
