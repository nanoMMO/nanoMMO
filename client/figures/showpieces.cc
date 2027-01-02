#include "client/figures/showpieces.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/growth.h"
#include "client/figures/relief.h"
#include "client/render/shade.h"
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

/// A piece of ground that has broken loose, as a corner of the rim has it.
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

/// How the two ends of a twig meet the neighbors.
struct Joint {
  Vector2 side_from;
  Vector2 side_to;
  float tall_from = 1.0f;
  float tall_to = 1.0f;
  bool last = true;
};

/// Miters the bends, where two twigs of one line share a side and a height.
std::vector<Joint> JoinTwigs(const Moment& m, std::span<const Twig> twigs) {
  std::vector<Joint> joints;
  joints.reserve(twigs.size());
  // The latest twig of each depth.
  std::array<std::size_t, 8> latest{};
  for (std::size_t i = 0; i < twigs.size(); ++i) {
    const Twig& twig = twigs[i];
    const Vector2 way = Vector2Normalize(Vector2Subtract(twig.to, twig.from));
    const Vector2 side = {way.y, -way.x};
    const auto tall = [&](uint32_t what) {
      return 0.6f + 0.8f * m.Random(static_cast<uint32_t>(i), what);
    };
    Joint joint = {.side_from = side,
                   .side_to = side,
                   .tall_from = tall(94),
                   .tall_to = tall(95)};
    std::size_t& before = latest[static_cast<std::size_t>(twig.depth) % 8];
    if (before < i && twigs[before].depth == twig.depth &&
        twigs[before].to.x == twig.from.x &&
        twigs[before].to.y == twig.from.y) {
      Joint& other = joints[before];
      other.side_to = Vector2Normalize(Vector2Add(other.side_to, side));
      other.last = false;
      joint.side_from = other.side_to;
      joint.tall_from = other.tall_to;
    }
    before = i;
    joints.push_back(joint);
  }
  return joints;
}

}  // namespace

/// Raised earth on both sides of a crack, which is `wide` from the middle to
/// the side at most.
void AddLips(const Moment& m, Canvas& canvas, std::span<const Vector3> line,
             float wide, float grown, float left) {
  std::vector<Station> stations;
  for (std::size_t i = 0; i < line.size(); ++i) {
    const float share =
        static_cast<float>(i) / static_cast<float>(line.size() - 1);
    if (share > grown) {
      break;
    }
    const Vector3 way = Vector3Subtract(line[std::min(i + 1, line.size() - 1)],
                                        line[i > 0 ? i - 1 : 0]);
    const float full = wide * (1.0f - 0.8f * share);
    stations.push_back(
        {.at = {line[i].x, line[i].y - 0.05f, line[i].z},
         .side = Vector3Normalize({way.z, 0.0f, -way.x}),
         .wide = full,
         .tall =
             (0.9f + 0.5f * m.Random(static_cast<uint32_t>(i), 93)) * full});
  }
  AddGroove(
      canvas.pieces, stations,
      {.lip = canvas.look ? EarthOf(*canvas.look) : BROWN, .filled = false},
      left);
}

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
      m.fx.shades_size() > 0 ? m.Shade(0) : Shade(hottest, 0.4f);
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
    AddLips(m, canvas, line, 0.5f * paint.wide, grown, 1.0f - gone);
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
          Shade(PatchyGroundColor(canvas.terrain, *canvas.look, over, 1.0f),
                0.76f + 0.18f * m.Random(cell, 7));
      AddSlab(canvas, slab, turf, ColorLerp(earth, glow, 0.35f * hot),
              0.3f * hot);
    }
  }
}

/// A ridge of ice, the crest a little off the middle.
std::array<Edge, 4> IceSection(Color pale, Color deep) {
  return {Edge{1.0f, 0.0f, ColorLerp(deep, pale, 0.85f)},
          {0.25f, 1.0f, pale},
          {-0.15f, 0.95f, ColorLerp(deep, pale, 0.4f)},
          {-1.0f, 0.0f}};
}

/// The pattern of a snowflake on the ground. A line grows out from the middle
/// once the blade has passed over it, and the rime from the lines into the
/// sectors between them.
///
///          |     /      A point of a sector is `along` one arm and then
///          |    /       `aside` at 60 degrees from it, both as shares of the
///          |  _/ aside  reach. The hexagon ends where they sum up to 1.
///    along |_/
///          o
class Frost {
 public:
  static constexpr int kArms = 6;
  static constexpr float kSixth = PI / 3.0f;

  Frost(const Moment& m, const Canvas& canvas,
        const std::array<float, kArms>& grown)
      : m_(m), canvas_(canvas), grown_(grown) {}

  /// Straight ridges of ice from the middle to the corners.
  void DrawArms(Color color, Color deep, float left, float gleam) const {
    constexpr int kParts = 8;
    for (int k = 0; k < kArms; ++k) {
      const float front = std::min(grown_[k], 1.0f);
      if (front <= 0.0f) {
        continue;
      }
      const Vector2 way = Way(k);
      std::array<Station, kParts + 1> line;
      for (int j = 0; j <= kParts; ++j) {
        const float share = front * static_cast<float>(j) / kParts;
        const float tip = std::min((front - share) * 5.0f, 1.0f);
        const float wide = m_.fx.size() * (0.034f - 0.018f * share) * tip;
        line[j] = {.at = Laid(Vector2Scale(way, share * m_.fx.size()), kBase),
                   .side = {way.y, 0.0f, -way.x},
                   .wide = wide,
                   .tall = 0.95f * wide + 0.02f * tip};
      }
      AddRelief(canvas_.pieces, line, IceSection(color, deep),
                {.glow = 0.12f + 0.4f * gleam,
                 .gloss = 0.6f,
                 .left = left,
                 .clear = 0.55f});
      if (front < 1.0f) {
        // The end that grows shines.
        const Vector3 at = Laid(Vector2Scale(way, front * m_.fx.size()), 0.14f);
        const float half = 0.09f;
        canvas_.strokes.Use({.style = Strokes::Style::kSoft,
                             .bright = 1.6f * m_.calm,
                             .cover = 0.8f});
        canvas_.strokes.Quad(
            {OnScreen(canvas_, at, -half, -half), -1, -1, color},
            {OnScreen(canvas_, at, half, -half), 1, -1, color},
            {OnScreen(canvas_, at, -half, half), -1, 1, color},
            {OnScreen(canvas_, at, half, half), 1, 1, color});
      }
    }
  }

  /// Fine needles at 60 degrees off the arms, which meet halfway to the next.
  void DrawNeedles(Color color, Color deep, float left) const {
    constexpr int kNeedles = 9;
    for (int k = 0; k < kArms; ++k) {
      for (int i = 1; i <= kNeedles; ++i) {
        const float along = static_cast<float>(i) / (kNeedles + 1);
        const float longest = std::min(along, 1.0f - along);
        const float shown = std::min(0.8f * (grown_[k] - along), longest);
        if (shown <= 0.0f) {
          continue;
        }
        for (const int next : {1, -1}) {
          const Vector2 way = Way(k + next);
          const Vector2 root = Vector2Scale(Way(k), along * m_.fx.size());
          const Vector2 tip =
              Vector2Add(root, Vector2Scale(way, shown * m_.fx.size()));
          const Vector3 side{way.y, 0.0f, -way.x};
          const float wide = 0.0085f * m_.fx.size();
          const std::array<Station, 2> line = {
              Station{.at = Laid(root, kBase + 0.02f),
                      .side = side,
                      .wide = wide,
                      .tall = 1.3f * wide},
              {.at = Laid(tip, kBase + 0.02f),
               .side = side,
               .wide = 0.0f,
               .tall = 0.0f}};
          AddRelief(
              canvas_.pieces, line, IceSection(color, deep),
              {.glow = 0.1f, .gloss = 0.5f, .left = left, .clear = 0.55f});
        }
      }
    }
  }

  /// Plates of ice between the arms, which end in a broken line.
  void DrawRime(Color color, Color deep, float left) const {
    const auto corner = [&](int k, int a, int b) {
      const float along = static_cast<float>(a) / kSteps;
      const float aside = static_cast<float>(b) / kSteps;
      const float there =
          std::clamp(
              3.0f * std::max(grown_[k] - along - 1.75f * aside,
                              grown_[(k + 1) % kArms] - aside - 1.75f * along),
              0.0f, 1.0f) *
          left;
      const Vector2 off = Off(k, a, b);
      // Level along the arms, where the next sector meets it.
      const float rises =
          a == 0 || b == 0
              ? 0.015f
              : 0.07f *
                    m_.Random(static_cast<uint32_t>(k * 64 + a * 8 + b), 90);
      return Plate{.at = Laid(off, kBase + rises * there), .there = there};
    };
    const auto lay = [&](const Plate& a, const Plate& b, const Plate& c,
                         uint32_t which) {
      if (std::max({a.there, b.there, c.there}) <= 0.0f) {
        return;
      }
      const Color tone =
          ColorLerp(deep, color, 0.3f + 0.4f * m_.Random(which, 91));
      // The ground shows through, and some plates have a crack along a side.
      const auto finish = [](const Plate& one) {
        return Finish{
            .glow = 0.05f, .gloss = 0.75f, .left = one.there, .clear = 0.62f};
      };
      const bool cracked = m_.Random(which, 94) < 0.45f;
      const Color line = cracked ? Fade(tone, 0.0f) : tone;
      canvas_.pieces.Add({a.at, b.at, c.at}, {line, line, tone},
                         {finish(a), finish(b), finish(c)});
    };
    for (int k = 0; k < kArms; ++k) {
      for (int a = 0; a < kSteps; ++a) {
        for (int b = 0; a + b < kSteps; ++b) {
          const auto which = static_cast<uint32_t>(k * 128 + a * 16 + 2 * b);
          const Plate right = corner(k, a + 1, b);
          const Plate far = corner(k, a, b + 1);
          lay(corner(k, a, b), right, far, which);
          if (a + b + 2 <= kSteps) {
            lay(right, corner(k, a + 1, b + 1), far, which + 1);
          }
        }
      }
      DrawRim(k, color, deep, left);
    }
  }

 private:
  /// In meters, how far the ice is over the ground.
  static constexpr float kBase = 0.05f;
  /// Plates along an arm.
  static constexpr int kSteps = 6;

  struct Plate {
    Vector3 at;
    float there = 0.0f;
  };

  // A corner of the plates of a sector, `a` steps along the first arm and `b`
  // along the next. The outer ones between the arms jut out and fall back by
  // turns.
  Vector2 Off(int k, int a, int b) const {
    const Vector2 even = Vector2Scale(
        Vector2Add(Vector2Scale(Way(k), static_cast<float>(a)),
                   Vector2Scale(Way(k + 1), static_cast<float>(b))),
        m_.fx.size() / kSteps);
    if (a == 0 || b == 0 || a + b < kSteps) {
      return even;
    }
    const float dice = m_.Random(static_cast<uint32_t>(k * 16 + b), 93);
    return Vector2Scale(even,
                        b % 2 == 0 ? 1.0f + 0.3f * dice : 0.94f - 0.26f * dice);
  }

  // The thick edge from the end of one arm to the next.
  void DrawRim(int k, Color color, Color deep, float left) const {
    const float reach = m_.fx.size();
    const Vector2 out = Vector2Normalize(Vector2Add(Way(k), Way(k + 1)));
    std::array<Station, kSteps + 1> line;
    float most = 0.0f;
    for (int j = 0; j <= kSteps; ++j) {
      const float aside = static_cast<float>(j) / kSteps;
      const float along = 1.0f - aside;
      const float there = std::clamp(
          3.0f * std::max(grown_[k] - along - 1.75f * aside,
                          grown_[(k + 1) % kArms] - aside - 1.75f * along),
          0.0f, 1.0f);
      most = std::max(most, there);
      const bool ends = j == 0 || j == kSteps;
      const float rough = m_.Random(static_cast<uint32_t>(k * 16 + j), 92);
      line[j] = {
          .at = Laid(Off(k, kSteps - j, j), 0.0f),
          .side = {out.x, 0.0f, out.y},
          .wide = reach * (0.02f + (ends ? 0.0f : 0.012f * rough)) * there,
          .tall = (ends ? 0.06f : 0.05f + 0.09f * rough) * there};
    }
    if (most <= 0.0f) {
      return;
    }
    const std::array<Edge, 4> section = {
        Edge{1.6f, 0.0f, ColorLerp(deep, color, 0.25f)},
        {0.7f, 0.85f, color},
        {-0.5f, 1.0f, ColorLerp(deep, color, 0.55f)},
        {-1.6f, 0.4f}};
    AddRelief(canvas_.pieces, line, section,
              {.glow = 0.08f, .gloss = 0.8f, .left = left, .clear = 0.5f});
  }

  Vector2 Way(int arm) const {
    const float turn = m_.yaw + kSixth * static_cast<float>(arm);
    return {std::sin(turn), std::cos(turn)};
  }

  // On the ground, and up to 9 cm over a dip in it to keep the lines straight.
  Vector3 Laid(Vector2 off, float above) const {
    Vector3 at = OnGround(canvas_.terrain, m_.at, off, above);
    const float far = Vector2Length(off) / m_.fx.size();
    if (far > 0.001f) {
      const Vector3 rim = OnGround(canvas_.terrain, m_.at,
                                   Vector2Scale(off, 1.0f / far), above);
      const Vector3 middle = OnGround(canvas_.terrain, m_.at, {}, above);
      at.y = std::clamp(std::lerp(middle.y, rim.y, far), at.y, at.y + 0.09f);
    }
    return at;
  }

  const Moment& m_;
  const Canvas& canvas_;
  /// How far each line has got as a share of the reach, and on past it.
  std::array<float, kArms> grown_;
};

/// When the blade has passed over a direction, in seconds into the cast.
std::optional<float> PassedAt(const Moment& m, float turn) {
  const Vector2 way{std::sin(turn), std::cos(turn)};
  std::optional<float> before;
  for (const BladeAt& blade : m.blade) {
    if (blade.at < m.now - m.age) {
      continue;
    }
    if (blade.at > m.now) {
      break;
    }
    const Vector2 tip{blade.tip.x - m.feet.x, blade.tip.z - m.feet.z};
    const float side = tip.x * way.y - tip.y * way.x;
    const bool ahead = tip.x * way.x + tip.y * way.y > 0.0f;
    if (before && ahead && (*before < 0.0f) != (side < 0.0f)) {
      return blade.at;
    }
    before = ahead ? std::optional(side) : std::nullopt;
  }
  return std::nullopt;
}

/// How far the lines of a snowflake have got, as shares of the reach. They go
/// on to 1.8 for the rime between them.
std::array<float, Frost::kArms> GrownArms(const Moment& m) {
  constexpr float kGrow = 0.26f;
  constexpr float kArm = 0.6f;
  std::array<float, Frost::kArms> grown{};
  const float drawn = static_cast<float>(m.fx.drawn_ms()) / 1000.0f;
  if (drawn <= 0.0f) {
    grown.fill(1.12f * EaseOut(std::min(m.age / kGrow, 1.0f)) +
               0.7f * std::clamp((m.age - kGrow) / kGrow, 0.0f, 1.0f));
    return grown;
  }
  for (int k = 0; k < Frost::kArms; ++k) {
    // Lines that the blade has missed grow as the ice is about to rise.
    const float last = m.now - m.age + drawn - 0.5f * kArm;
    const float from =
        PassedAt(m, m.yaw + Frost::kSixth * static_cast<float>(k))
            .value_or(last);
    grown[k] =
        1.8f * std::clamp((m.now - std::min(from, last)) / kArm, 0.0f, 1.0f);
  }
  return grown;
}

/// A crystal as it stands on the ground.
struct Standing {
  Vector3 foot;
  /// The way of the tip, and the way across it.
  Vector3 up;
  Vector3 across;
  float tall = 1.0f;
  float wide = 0.2f;
};

/// The shards of a broken crystal `t` seconds after it broke.
void DrawShards(const Moment& m, Canvas& canvas, const Standing& crystal,
                uint32_t which, int count, float t) {
  constexpr float kGravity = 9.8f;
  const Color pale = m.Main();
  const Color deep = m.fx.shades_size() > 0 ? m.Shade(0) : Shade(pale, 0.5f);
  const Vector3 out = Vector3Normalize(
      {crystal.foot.x - m.at.x, 0.0f, crystal.foot.z - m.at.z});
  for (int k = 0; k < count; ++k) {
    const uint32_t i = which * 8u + static_cast<uint32_t>(k);
    const float life = m.stay * (0.55f + 0.45f * m.Random(i, 20));
    if (t >= life) {
      continue;
    }
    const float share =
        (static_cast<float>(k) + 0.3f) / static_cast<float>(count);
    const float fast = 2.0f + 5.0f * m.Random(i, 21);
    const float aside = 3.0f * (m.Random(i, 22) - 0.5f);
    const float rise = 2.0f + 4.5f * m.Random(i, 23) * (0.5f + share);
    // The air slows them.
    const float gone = (1.0f - std::exp(-1.6f * t)) / 1.6f;
    Vector3 at = Along(crystal.foot, crystal.up, share * crystal.tall);
    at.x += (fast * out.x - aside * out.z) * gone;
    at.z += (fast * out.z + aside * out.x) * gone;
    at.y += rise * t - 0.5f * kGravity * t * t;
    const float ground = canvas.terrain.HeightUnder(at.x, m.at.y, at.z) + 0.03f;
    const bool lies = at.y < ground;
    at.y = std::max(at.y, ground);
    const Vector3 axis = Vector3Normalize(
        {m.Random(i, 24) - 0.5f, 0.3f, m.Random(i, 25) - 0.5f});
    const float spin =
        (lies ? 0.6f : 1.0f) * (6.0f + 12.0f * m.Random(i, 26)) * t;
    const float left = std::clamp(2.2f * (1.0f - t / life), 0.0f, 1.0f);
    // One that flies at the camera would hide the rest.
    const float clear =
        std::clamp(0.4f * (Vector3Distance(at, canvas.eye) - 1.5f), 0.0f, 1.0f);
    const float small = (0.7f + 0.5f * m.Random(i, 27)) * left * clear;
    if (small <= 0.02f) {
      continue;
    }
    canvas.pieces.Add(
        Pieces::Shape::kShard,
        Laid(at, Vector3RotateByAxisAngle(crystal.across, axis, spin),
             Vector3RotateByAxisAngle(crystal.up, axis, spin),
             {small * 0.8f * crystal.wide,
              small * 1.3f * crystal.tall / static_cast<float>(count),
              small * 0.8f * crystal.wide}),
        deep, pale,
        {.glow = 0.2f * left, .gloss = 1.0f, .left = 1.0f, .clear = 0.8f});
  }
}

void DrawSnowflake(const Moment& m, Canvas& canvas) {
  constexpr float kGrow = 0.26f;
  const float reach = m.fx.size();
  const std::vector<Twig> flake = GrowSnowflake(m.Seed(), reach, m.yaw);
  const float drawn = static_cast<float>(m.fx.drawn_ms()) / 1000.0f;
  const std::array<float, Frost::kArms> grown = GrownArms(m);
  const float gone = m.Gone();
  const Color pale = m.Main();
  const Color deep = m.fx.shades_size() > 0 ? m.Shade(0) : Shade(pale, 0.5f);
  const float glint = std::fmod(m.age * 1.1f, 1.6f);
  const Frost frost(m, canvas, grown);
  frost.DrawRime(pale, deep, 1.0f - gone);
  frost.DrawNeedles(pale, deep, 1.0f - gone);
  frost.DrawArms(pale, deep, 1.0f - gone,
                 std::max(0.0f, 1.0f - 2.0f * std::abs(glint - 0.5f)));
  uint32_t i = 0;
  for (const Twig& twig : flake) {
    const float front = std::min(
        grown[i * static_cast<uint32_t>(Frost::kArms) / flake.size()], 1.12f);
    ++i;
    if (front <= twig.starts) {
      continue;
    }
    // A gleam runs out along the arms from time to time.
    const float gleam = std::max(
        0.0f, 1.0f - 6.0f * std::abs(glint - 0.5f * (twig.starts + twig.ends)));
    if (twig.depth > 0) {
      const float shown = std::min(
          (front - twig.starts) / std::max(twig.ends - twig.starts, 0.01f),
          1.0f);
      const Vector2 end = Vector2Lerp(twig.from, twig.to, shown);
      const Vector2 way = Vector2Normalize(Vector2Subtract(twig.to, twig.from));
      const Vector3 side{way.y, 0.0f, -way.x};
      const float wide = 0.032f * reach * twig.wide_from;
      const std::array<Station, 2> line = {
          Station{.at = OnGround(canvas.terrain, m.at, twig.from, 0.06f),
                  .side = side,
                  .wide = wide,
                  .tall = 1.05f * wide},
          {.at = OnGround(canvas.terrain, m.at, end, 0.06f),
           .side = side,
           .wide = wide * std::max(twig.wide_to, 0.12f),
           .tall = 0.3f * wide}};
      AddRelief(
          canvas.pieces, line, IceSection(pale, deep),
          {.glow = 0.12f + 0.4f * gleam, .gloss = 0.6f, .left = 1.0f - gone});
    }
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
      // From the blade outward once it's in the ground.
      const float t = drawn > 0.0f ? m.age - drawn - 0.14f * far
                                   : (front - when) * kGrow / 1.12f * 1.6f +
                                         std::max(m.age - kGrow, 0.0f);
      if (far < 0.24f || t <= 0.0f) {
        continue;
      }
      const float crumbles =
          std::clamp(1.7f * gone - 0.7f * (1.0f - far), 0.0f, 1.0f);
      const float tall = (twig.depth == 0   ? std::lerp(1.6f, 0.7f, far)
                          : twig.depth == 1 ? 0.72f
                                            : 0.36f) *
                         (0.6f + 1.25f * m.Random(one, 2) * m.Random(one, 2)) *
                         std::sqrt(reach / 4.0f) *
                         Overshoot(std::min(t / 0.15f, 1.0f));
      const float wide = (twig.depth == 2 ? 0.09f : 0.16f + 0.1f * tall) *
                         (0.8f + 0.5f * m.Random(one, 3));
      const Vector2 out = Vector2Normalize(at);
      const float lean = 0.1f + 0.75f * m.Random(one, 4);
      const float aside = 0.8f * (m.Random(one, 5) - 0.5f);
      const Vector3 way = Vector3Normalize(
          {lean * out.x - aside * out.y, 1.0f, lean * out.y + aside * out.x});
      const Vector3 turned = Vector3Normalize(
          Vector3CrossProduct(way, {std::cos(6.0f * m.Random(one, 6)), 0.0f,
                                    std::sin(6.0f * m.Random(one, 6))}));
      const Vector3 foot = OnGround(canvas.terrain, m.at, at, -0.05f);
      // They break from the blade outward.
      const float broken = m.age - m.span - 0.09f * far;
      if (m.fx.count() > 0 && broken > 0.0f) {
        const int shards =
            std::max(static_cast<int>(m.fx.count()) - 2 * twig.depth, 1);
        DrawShards(m, canvas,
                   {.foot = foot,
                    .up = way,
                    .across = turned,
                    .tall = tall,
                    .wide = wide},
                   one, shards, broken);
        continue;
      }
      canvas.pieces.Add(
          twig.depth == 2 ? Pieces::Shape::kIcicle : Pieces::Shape::kCrystal,
          Laid(foot, turned, way, {wide, tall, wide}), deep, pale,
          {.glow = 0.1f + 0.3f * gleam,
           .gloss = 1.0f,
           .left = m.fx.count() > 0 ? 1.0f : 1.0f - crumbles,
           .clear = 1.0f});
    }
  }
}

/// `share` of the way along a smooth curve through the knots.
Vector2 Through(std::span<const Vector2> knots, float share) {
  const float at = share * static_cast<float>(knots.size() - 1);
  const std::size_t k =
      std::min(static_cast<std::size_t>(at), knots.size() - 2);
  return GetSplinePointCatmullRom(
      knots[k > 0 ? k - 1 : 0], knots[k], knots[k + 1],
      knots[std::min(k + 2, knots.size() - 1)], at - static_cast<float>(k));
}

/// The bird that the blade draws in the air, 1 from the middle to where a wing
/// bends down.
struct DrawnBird {
  static constexpr int kFeathers = 6;
  static constexpr std::array<Vector2, 9> kWings = {{{-1.5f, 0.24f},
                                                     {-1.1f, 0.5f},
                                                     {-0.66f, 0.58f},
                                                     {-0.27f, 0.2f},
                                                     {0.0f, -0.22f},
                                                     {0.27f, 0.2f},
                                                     {0.66f, 0.58f},
                                                     {1.1f, 0.5f},
                                                     {1.5f, 0.24f}}};
  static constexpr std::array<Vector2, 5> kNeck = {{{0.0f, -0.3f},
                                                    {0.07f, 0.06f},
                                                    {-0.05f, 0.4f},
                                                    {0.05f, 0.62f},
                                                    {0.24f, 0.5f}}};
  static constexpr std::array<Vector2, 4> kPlume = {
      {{0.0f, -0.2f}, {0.05f, -0.5f}, {0.2f, -0.74f}, {0.42f, -0.8f}}};

  /// The feather that hangs from `share` of the way along both wings.
  static std::array<Vector2, 3> Feather(float share) {
    const Vector2 root = Through(kWings, share);
    const float side = root.x < 0.0f ? -1.0f : 1.0f;
    // Straight down at the body, and more to the side the further out.
    const float turned = side * 0.52f * std::abs(root.x);
    const float length = 0.42f + 0.36f * std::abs(root.x);
    const Vector2 way{std::sin(turned), -std::cos(turned)};
    return {{root,
             Vector2Add(root, Vector2Scale(way, 0.5f * length)),
             {root.x + way.x * length + side * 0.1f * length,
              root.y + way.y * length}}};
  }
};

void DrawOutline(const Moment& m, float drawn, Canvas& canvas) {
  constexpr float kFades = 0.16f;
  constexpr float kWide = 1.25f;
  constexpr float kGrows = 0.18f;
  // In meters, back round the player as the blade goes.
  constexpr float kSwept = 0.36f;
  const float gone = std::max((m.age - drawn) / kFades, 0.0f);
  if (drawn <= 0.0f || gone >= 1.0f) {
    return;
  }
  const Vector3 ahead = AheadOf(m.yaw);
  const Vector3 right = RightOf(m.yaw);
  const float pushed = 0.95f + 1.8f * gone;
  const Vector3 middle = OnGround(canvas.terrain, m.at,
                                  {ahead.x * pushed, ahead.z * pushed}, 1.4f);
  const Color gold = m.Main();
  const Color red = m.fx.shades_size() > 0 ? m.Shade(0) : Shade(gold, 0.6f);
  const auto flame = [&](std::span<const Vector2> knots, Paint paint) {
    std::array<Vector3, 6 * (DrawnBird::kWings.size() - 1) + 1> points;
    const std::span<Vector3> line =
        std::span(points).first(6 * (knots.size() - 1) + 1);
    for (std::size_t i = 0; i < line.size(); ++i) {
      const Vector2 at = Through(
          knots, static_cast<float>(i) / static_cast<float>(line.size() - 1));
      line[i] = Along(Along(middle, right, kWide * at.x), kUp, kWide * at.y);
      line[i] = Along(line[i], ahead, -kSwept * at.x * at.x);
    }
    paint.style = Strokes::Style::kFlame;
    paint.bright *= m.calm;
    paint.left = 1.0f - gone;
    paint.flow = -2.0f * m.age;
    PaintLine(canvas, line, paint);
  };
  // The blade goes along both wings, and the rest grows from where it was.
  const float sweep = 0.66f * drawn;
  const auto grown = [&](float share) {
    return Smooth(std::clamp((m.age - sweep * share) / kGrows, 0.0f, 1.0f));
  };
  const int feathers =
      std::max(static_cast<int>(std::lround(DrawnBird::kFeathers * m.many)), 2);
  for (const float side : {-1.0f, 1.0f}) {
    const uint32_t wing = side < 0.0f ? 0 : 1;
    for (int f = 0; f < feathers; ++f) {
      const float in =
          std::lerp(0.04f, 0.4f,
                    static_cast<float>(f) / static_cast<float>(feathers - 1));
      const float share = side < 0.0f ? in : 1.0f - in;
      flame(DrawnBird::Feather(share),
            {.wide = 0.15f,
             .color = ColorLerp(gold, red, 0.65f),
             .bright = 1.2f,
             .seed = m.Random(4 + static_cast<uint32_t>(f), wing),
             .swell = 0.3f,
             .to = grown(share)});
    }
    std::array<Vector2, DrawnBird::kPlume.size()> plume = DrawnBird::kPlume;
    for (Vector2& knot : plume) {
      knot.x *= side;
    }
    flame(plume, {.wide = 0.2f,
                  .color = ColorLerp(gold, red, 0.45f),
                  .bright = 1.3f,
                  .seed = m.Random(2, wing),
                  .swell = 0.3f,
                  .to = grown(0.5f)});
  }
  flame(DrawnBird::kNeck, {.wide = 0.24f,
                           .color = gold,
                           .bright = 1.5f,
                           .seed = m.Random(1, 0),
                           .swell = 0.25f,
                           .to = grown(0.5f)});
  const float along = std::min(m.age / sweep, 1.0f);
  for (const auto& [wide, color] :
       {std::pair{0.3f, gold}, std::pair{0.12f, Hot(gold, 0.9f)}}) {
    flame(DrawnBird::kWings, {.wide = wide,
                              .color = color,
                              .bright = 1.5f,
                              .seed = m.Random(3, 0),
                              .full = 0.4f,
                              .to = along});
  }
}

void DrawFirebird(const Moment& cast, Canvas& canvas) {
  const float drawn = static_cast<float>(cast.fx.drawn_ms()) / 1000.0f;
  DrawOutline(cast, drawn, canvas);
  if (cast.age < drawn) {
    return;
  }
  Moment m = cast;
  m.age -= drawn;
  m.span -= drawn;
  constexpr int kFeathers = 9;
  constexpr int kSteps = 7;
  const float u = std::min(m.age / m.span, 1.0f);
  const float gone = m.Gone();
  const float flown = 1.0f - (1.0f - u) * (1.0f - u);
  const Vector3 ahead = AheadOf(m.yaw);
  const Vector3 right = RightOf(m.yaw);
  const float open = Smooth(u / 0.5f);
  // Half as wide as the skill reaches to the sides.
  const float span = m.fx.size() * 0.5f * (0.16f + 0.84f * open);
  Vector3 body = OnGround(canvas.terrain, m.at,
                          {ahead.x * (0.7f + m.fx.size() * flown),
                           ahead.z * (0.7f + m.fx.size() * flown)},
                          1.15f + 0.35f * std::sin(PI * u) + 0.9f * gone);
  // It rears up, which shows the wings to who's behind it.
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
  const Color red = m.fx.shades_size() > 0 ? m.Shade(0) : Shade(gold, 0.6f);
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
    // The arm of the wing, over the roots of the feathers.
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
  // From the beak down to the streamers of the tail.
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
  const Color earth = canvas.look ? EarthOf(*canvas.look) : BROWN;
  const Groove groove = {
      .lip = ColorLerp(ColorLerp(earth, WHITE, 0.12f), burnt, 0.15f * hot),
      .bed = ColorLerp(burnt, m.Main(), std::sqrt(hot)),
      .glow = std::sqrt(hot)};
  // For the finest twigs, 6 triangles where a groove takes 10.
  const std::array<Edge, 4> thin = {Edge{1.7f, -0.5f, groove.lip},
                                    {0.7f, 0.6f, groove.bed, groove.glow},
                                    {-0.7f, 0.6f, groove.lip},
                                    {-1.7f, -0.5f}};
  const std::vector<Joint> joints = JoinTwigs(m, roots);
  for (std::size_t i = 0; i < roots.size(); ++i) {
    const Twig& twig = roots[i];
    if (front <= twig.starts || (twig.depth > 1 && m.many < 0.6f)) {
      continue;
    }
    const auto station = [&](Vector2 at, float share, Vector2 side,
                             float tall) {
      const float far = std::min(Vector2Length(at) / reach, 1.0f);
      const float wide =
          (0.036f * reach * share + 0.012f) * (1.0f - 0.7f * far);
      return Station{.at = OnGround(canvas.terrain, m.at, at, 0.03f),
                     .side = {side.x, 0.0f, side.y},
                     .wide = share > 0.0f ? wide : 0.0f,
                     .tall = tall * (0.6f * wide + 0.012f)};
    };
    const Joint& joint = joints[i];
    const std::array<Station, 2> line = {
        station(twig.from, twig.wide_from, joint.side_from, joint.tall_from),
        station(twig.to, joint.last ? 0.0f : twig.wide_to, joint.side_to,
                joint.tall_to)};
    const float far = Vector2Length(twig.from) / reach;
    const float left =
        std::clamp(1.0f - gone * (0.8f + 0.7f * far), 0.0f, 1.0f);
    if (twig.depth > 1) {
      AddRelief(canvas.pieces, line, thin, {.left = left});
    } else {
      AddGroove(canvas.pieces, line, groove, left);
    }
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
    // It closes from the top down, as if zipped.
    const float zipped = std::clamp(
        1.0f - 2.2f * std::max(u - 1.0f + 1.4f * gone, 0.0f), 0.0f, 1.0f);
    // The lips are torn, and not cut.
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
  Vector3 middle = m.at;
  if (!m.marked) {
    middle = Along(m.feet, AheadOf(m.yaw), ahead);
    middle.y += m.fx.up();
  }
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
              {.style = Strokes::Style::kRift,
               .wide = (0.15f + 0.03f * m.Random(i, 0)) * scale,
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
  const float open = Overshoot(Smooth(m.Done())) *
                     (1.0f - EaseIn(std::max(2.0f * gone - 1.0f, 0.0f)));
  const float ahead = m.fx.ahead() > 0.0f ? m.fx.ahead() : 1.2f;
  Vector3 middle = m.at;
  if (!m.marked) {
    middle = Along(m.feet, AheadOf(m.yaw), ahead);
    middle.y += m.fx.up();
  }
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
    const Color stem =
        canvas.look ? Shade(canvas.look->grass, 0.75f) : DARKGREEN;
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
      // Each cut runs on past the corners.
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

// Four long rays and four short ones, turned to the eye.
void AddStar(Canvas& canvas, Vector3 at, float size, float turn, Color color,
             float bright) {
  constexpr int kRays = 8;
  canvas.strokes.Use({.style = Strokes::Style::kGlow,
                      .bright = bright,
                      .cover = 1.0f,
                      .seed = 0.0f});
  const auto corner = [&](float angle, float out) {
    return Strokes::Corner{.at = OnScreen(canvas, at, out * std::sin(angle),
                                          out * std::cos(angle)),
                           .color = color};
  };
  for (int i = 0; i < kRays; ++i) {
    const float way = turn + 2.0f * PI * static_cast<float>(i) / kRays;
    const float out = size * (i % 2 == 0 ? 1.0f : 0.4f);
    const float half = PI / kRays;
    canvas.strokes.Add(corner(way, out), corner(way - half, 0.13f * size),
                       corner(way + half, 0.13f * size));
    canvas.strokes.Add({.at = at, .color = color},
                       corner(way + half, 0.13f * size),
                       corner(way - half, 0.13f * size));
  }
}

void DrawConstellation(const Moment& m, Canvas& canvas) {
  constexpr float kQuick = 0.07f;
  // Of stay_ms, until all are in the target.
  constexpr float kFalls = 0.4f;
  const float gone = m.Gone();
  std::vector<Vector3> stars;
  std::vector<float> ages;
  for (const Perch& perch : m.perches) {
    if (perch.home || m.now < perch.at) {
      break;
    }
    const Vector3 heart =
        Vector3Add(perch.mark.at, {0.0f, 0.55f * perch.mark.height, 0.0f});
    stars.push_back(Vector3Lerp(ShouldersAt(perch.place), heart,
                                EaseIn(std::min(gone / kFalls, 1.0f))));
    ages.push_back(m.now - perch.at);
  }
  if (gone >= kFalls) {
    return;
  }
  const Color line = m.fx.shades_size() > 0 ? m.Shade(0) : m.Main();
  const float tall = m.perches.empty() ? 1.0f : m.perches[0].mark.height;
  const float size =
      m.fx.size() * std::clamp(std::sqrt(0.5f * tall), 0.8f, 1.6f);
  for (std::size_t i = 0; i < stars.size(); ++i) {
    const auto k = static_cast<uint32_t>(i);
    if (i > 0) {
      // As on a chart, a line stops short of the stars.
      const Vector3 way = Vector3Subtract(stars[i], stars[i - 1]);
      const float length = Vector3Length(way);
      const float gap = std::min(0.75f * size, 0.3f * length);
      const Vector3 from = Along(stars[i - 1], Vector3Normalize(way), gap);
      const Vector3 to = Along(stars[i], Vector3Normalize(way), -gap);
      // Close together at the ends, which PaintLine rounds between two points.
      std::array<Vector3, 6> points;
      constexpr std::array<float, 6> kAt = {0.0f,  0.02f, 0.08f,
                                            0.92f, 0.98f, 1.0f};
      std::ranges::transform(kAt, points.begin(),
                             [&](float t) { return Vector3Lerp(from, to, t); });
      PaintLine(canvas, points,
                {.style = Strokes::Style::kGlow,
                 .wide = 0.15f * size,
                 .color = line,
                 .bright = 2.8f * m.calm,
                 .cover = 1.0f,
                 .seed = m.Random(k, 0),
                 .swell = 0.5f,
                 .full = 0.12f,
                 .to = EaseOut(std::min(ages[i] / kQuick, 1.0f)),
                 .left = 1.0f - gone / kFalls});
    }
    const float born = Overshoot(std::min(ages[i] / 0.12f, 1.0f));
    const float twinkle =
        1.0f + 0.14f * std::sin(11.0f * m.now + 6.0f * m.Random(k, 1));
    AddStar(canvas, stars[i],
            size * born * twinkle * (0.8f + 0.4f * m.Random(k, 2)),
            0.3f * (m.Random(k, 3) - 0.5f), m.Main(),
            (1.6f + 1.4f * std::exp(-ages[i] / 0.1f)) * m.calm);
  }
}

}  // namespace nanommo
