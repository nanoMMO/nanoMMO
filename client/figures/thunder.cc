#include "client/figures/thunder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raymath.h>

namespace nanommo {

namespace {

/// Shapes a second that an arc goes through.
constexpr float kFlicker = 22.0f;

Vector3 Along(Vector3 from, Vector3 way, float by) {
  return Vector3Add(from, Vector3Scale(way, by));
}

/// Dice for the shape that an arc has now.
class Flicker {
 public:
  explicit Flicker(const Moment& m)
      : m_(m), tick_(static_cast<uint32_t>(m.age * kFlicker)) {}

  /// From 0 to 1.
  float Of(uint32_t i, uint32_t what) const {
    return m_.Random(i + 131u * tick_, what);
  }

  /// From -1 to 1.
  float Off(uint32_t i, uint32_t what) const {
    return 2.0f * Of(i, what) - 1.0f;
  }

 private:
  const Moment& m_;
  uint32_t tick_;
};

void DrawArc(const Moment& m, Canvas& canvas, const Flicker& dice, uint32_t i,
             Vector3 from, Vector3 to, float stray, float wide, float left) {
  constexpr std::size_t kSteps = 7;
  std::array<Vector3, kSteps + 1> line;
  for (std::size_t j = 0; j <= kSteps; ++j) {
    const float share = static_cast<float>(j) / kSteps;
    const float loose = stray * std::sin(PI * share);
    const auto which = static_cast<uint32_t>(40 + 3 * j);
    line[j] =
        Vector3Add(Vector3Lerp(from, to, share),
                   {loose * dice.Off(i, which), loose * dice.Off(i, which + 1),
                    loose * dice.Off(i, which + 2)});
  }
  PaintLine(canvas, line,
            {.style = Strokes::Style::kSpark,
             .wide = wide,
             .color = m.Main(),
             .bright = 1.7f * m.calm,
             .cover = 0.9f,
             .full = 0.3f,
             .left = left});
}

// Behind the point of the blade, as jagged as the arcs.
void DrawCharge(const Moment& m, Canvas& canvas, const Flicker& dice,
                float grown) {
  constexpr float kLasts = 0.3f;
  for (uint32_t strand = 0; strand < 3; ++strand) {
    std::vector<Vector3> line;
    for (std::size_t i = 0; i < m.blade.size(); i += 4) {
      const BladeAt& blade = m.blade[i];
      if (blade.at < std::max(m.now - kLasts, m.now - m.age) ||
          blade.at > m.now) {
        continue;
      }
      const auto which = static_cast<uint32_t>(i) * 8u + strand;
      const float stray = 0.22f * m.fx.size();
      const float share = 1.0f - 0.22f * static_cast<float>(strand);
      const Vector3 at = Vector3Lerp(blade.hilt, blade.tip, share);
      line.push_back(Vector3Add(
          at, {stray * dice.Off(which, 70), stray * dice.Off(which, 71),
               stray * dice.Off(which, 72)}));
    }
    PaintLine(canvas, line,
              {.style = Strokes::Style::kSpark,
               .wide = (strand == 0 ? 0.34f : 0.2f) * (0.4f + 0.6f * grown),
               .color = m.Main(),
               .bright = 1.6f * m.calm,
               .cover = 0.9f,
               .swell = 0.85f,
               .full = 0.5f});
  }
}

void ChargeBlade(const Moment& m, Canvas& canvas) {
  const auto now = std::ranges::find_if(
      m.blade, [&](const BladeAt& blade) { return blade.at >= m.now; });
  if (m.blade.empty()) {
    return;
  }
  const BladeAt& blade = now != m.blade.end() ? *now : m.blade.back();
  const Flicker dice(m);
  const float grown = m.Done();
  const float left = 1.0f - m.Gone();
  DrawCharge(m, canvas, dice, grown);
  const Vector3 way = Vector3Subtract(blade.tip, blade.hilt);
  const auto count = static_cast<float>(m.Count());
  const int crawl = 2 + static_cast<int>(0.5f * count * grown);
  for (int k = 0; k < crawl; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const float from = 0.75f * dice.Of(i, 0);
    const float to = std::min(from + 0.25f + 0.4f * dice.Of(i, 1), 1.12f);
    DrawArc(m, canvas, dice, i, Along(blade.hilt, way, from),
            Along(blade.hilt, way, to), 0.28f * m.fx.size(),
            0.09f + 0.08f * grown, left);
  }
  // Out of the air and the ground, into the blade.
  const int jumps = static_cast<int>(0.5f * count * grown);
  for (int k = 0; k < jumps; ++k) {
    const auto i = static_cast<uint32_t>(100 + k);
    const float turn = 2.0f * PI * dice.Of(i, 2);
    const float far = m.fx.size() * (1.1f + 0.9f * dice.Of(i, 3));
    Vector3 start =
        OnGround(canvas.terrain, m.feet,
                 {far * std::sin(turn), far * std::cos(turn)}, 0.05f);
    if (k % 3 != 0) {
      start.y += 2.4f * dice.Of(i, 4);
    }
    DrawArc(m, canvas, dice, i, start,
            Along(blade.hilt, way, 0.3f + 0.7f * dice.Of(i, 5)),
            0.3f * m.fx.size(), 0.08f + 0.07f * grown, left);
  }
}

// Joints of a bolt, long strokes to one side with short ones back between them.
std::vector<Vector3> Zigzag(const Moment& m, const Canvas& canvas, Vector3 from,
                            Vector3 to, float swing, int strokes,
                            uint32_t which) {
  std::vector<Vector3> joints = {from};
  const float side = m.Random(which, 10) < 0.5f ? 1.0f : -1.0f;
  for (int k = 0; k < strokes; ++k) {
    const auto i = which + static_cast<uint32_t>(k);
    const float whole = static_cast<float>(strokes);
    const float down =
        (static_cast<float>(k) + 0.88f + 0.12f * m.Random(i, 11)) / whole;
    const float back =
        (static_cast<float>(k) + 0.68f + 0.1f * m.Random(i, 12)) / whole;
    const float calmer =
        swing * (1.0f - 0.45f * down) * (0.75f + 0.5f * m.Random(i, 13));
    if (k + 1 == strokes) {
      break;
    }
    joints.push_back(
        Along(Vector3Lerp(from, to, down), canvas.right, side * calmer));
    joints.push_back(Along(Vector3Lerp(from, to, back), canvas.right,
                           -side * 0.7f * calmer));
  }
  joints.push_back(to);
  return joints;
}

/// The look of a bolt from above to the point.
struct Bolt {
  float top = 1.0f;
  float bottom = 0.2f;
  /// The share of it that's there, from the top.
  float shown = 1.0f;
  float left = 1.0f;
};

// The sides are level across the screen, which makes the corners sharp.
void DrawBolt(const Moment& m, Canvas& canvas,
              const std::vector<Vector3>& joints, const Bolt& bolt) {
  const auto last = static_cast<float>(joints.size() - 1);
  const auto lay = [&](float times, const Strokes::How& how, Color color) {
    std::vector<Strokes::Rib> ribs;
    float along = 0.0f;
    for (std::size_t i = 0; i < joints.size(); ++i) {
      const float share = static_cast<float>(i) / last;
      Vector3 at = joints[i];
      float wide = std::lerp(bolt.top, bolt.bottom, share);
      if (share > bolt.shown) {
        if (i == 0) {
          return;
        }
        const float before = static_cast<float>(i - 1) / last;
        const float part = (bolt.shown - before) * last;
        at = Vector3Lerp(joints[i - 1], joints[i], part);
        wide = 0.0f;
      } else if (i + 1 == joints.size()) {
        wide = 0.0f;
      }
      if (i > 0) {
        along += Vector3Distance(at, ribs.back().at);
      }
      ribs.push_back(
          {.at = at,
           .side = Vector3Scale(canvas.right, 0.5f * times * wide + 0.004f),
           .along = 0.12f * along,
           .color = Fade(color, bolt.left)});
      if (share > bolt.shown) {
        break;
      }
    }
    canvas.strokes.Use(how);
    canvas.strokes.Strip(ribs);
  };
  lay(3.4f,
      {.style = Strokes::Style::kSpark, .bright = 0.8f * m.calm, .cover = 0.0f},
      m.Main());
  lay(1.0f,
      {.style = Strokes::Style::kBrush,
       .bright = 1.9f * m.calm,
       .cover = 1.0f,
       .seed = 0.37f},
      m.Main());
}

// Dark threads that wind around a bolt and stray from it.
void DrawDarkness(const Moment& m, Canvas& canvas,
                  const std::vector<Vector3>& joints, const Bolt& bolt) {
  constexpr int kThreads = 8;
  constexpr int kSteps = 4;
  const Flicker dice(m);
  const auto last = static_cast<float>(joints.size() - 1);
  for (uint32_t thread = 0; thread < kThreads; ++thread) {
    const float phase = 2.0f * PI * m.Random(thread, 80);
    std::vector<Vector3> line;
    for (std::size_t i = 0; i + 1 < joints.size(); ++i) {
      for (int k = 0; k < kSteps; ++k) {
        const float part = static_cast<float>(k) / kSteps;
        const float share = (static_cast<float>(i) + part) / last;
        if (share > bolt.shown) {
          continue;
        }
        const float wide = std::lerp(bolt.top, bolt.bottom, share);
        const auto which = thread * 64u + static_cast<uint32_t>(line.size());
        const float off =
            wide * (0.62f * std::sin(phase + 21.0f * share + 9.0f * m.age) +
                    0.3f * dice.Off(which, 81));
        Vector3 at = Along(Vector3Lerp(joints[i], joints[i + 1], part),
                           canvas.right, off);
        // In front of the bolt, by the camera.
        at = Along(at, Vector3Normalize(Vector3Subtract(canvas.eye, at)), 0.1f);
        line.push_back(at);
      }
    }
    PaintLine(canvas, line,
              {.style = Strokes::Style::kInk,
               .wide = (0.14f + 0.16f * m.Random(thread, 82)) * m.fx.size(),
               .color = m.Shade(0),
               .bright = 1.0f,
               .full = 0.35f,
               .left = bolt.left});
  }
}

}  // namespace

void DrawArcs(const Moment& m, Canvas& canvas) {
  if (m.fx.at() != skills::Fx::TARGET) {
    ChargeBlade(m, canvas);
    return;
  }
  const Flicker dice(m);
  const float left = 1.0f - std::max(m.Gone(), 0.6f * m.Done());
  const int count = std::max(static_cast<int>(left * m.Count()), 1);
  for (int k = 0; k < count; ++k) {
    const auto i = static_cast<uint32_t>(k);
    const auto spot = [&](uint32_t what, float far, float high) {
      const float turn = 2.0f * PI * dice.Of(i, what);
      return OnGround(canvas.terrain, m.at,
                      {far * std::sin(turn), far * std::cos(turn)},
                      high * dice.Of(i, what + 1));
    };
    // A third of them run off over the ground.
    const Vector3 from = spot(20, 0.35f, 1.7f);
    const Vector3 to =
        k % 3 == 0 ? spot(22, 1.6f * m.fx.size(), 0.1f) : spot(22, 0.45f, 1.8f);
    DrawArc(m, canvas, dice, i, from, to, 0.25f * m.fx.size(), 0.13f, left);
  }
}

void DrawThunder(const Moment& m, Canvas& canvas) {
  // In seconds. It's down at once, and strikes twice more as it goes out.
  constexpr float kFalls = 0.05f;
  constexpr std::array<float, 3> kStrikes = {0.0f, 0.17f, 0.31f};
  constexpr std::array<float, 3> kStrong = {1.0f, 0.75f, 0.5f};
  constexpr float kTall = 17.0f;
  constexpr int kStrokes = 5;
  const float life = std::max(m.span + m.stay, 0.1f);
  uint32_t strike = 0;
  for (std::size_t k = 0; k < kStrikes.size(); ++k) {
    if (m.age >= kStrikes[k]) {
      strike = static_cast<uint32_t>(k);
    }
  }
  const float t = m.age - kStrikes[strike];
  const float ends = strike + 1 < kStrikes.size() ? kStrikes[strike + 1] : life;
  const float faded =
      std::clamp((t - kFalls) / (ends - kStrikes[strike]), 0.0f, 1.0f);
  const float strong = kStrong[strike] * (1.0f - faded * faded);
  if (strong <= 0.02f) {
    return;
  }
  const uint32_t which = 200u * (strike + 1);
  const Vector3 sky =
      Vector3Add(Along(m.at, canvas.right, 5.0f * (m.Random(which, 1) - 0.5f)),
                 {0.0f, kTall, 0.0f});
  const std::vector<Vector3> joints =
      Zigzag(m, canvas, sky, m.at, 1.5f, kStrokes, which);
  const float shown = std::min(t / kFalls, 1.0f);
  const float thick = m.fx.size() * (0.35f + 0.65f * strong);
  const Bolt main = {.top = 1.5f * thick,
                     .bottom = 0.55f * thick,
                     .shown = shown,
                     .left = std::min(1.0f, 1.4f * strong)};
  DrawBolt(m, canvas, joints, main);
  if (m.fx.shades_size() > 0) {
    DrawDarkness(m, canvas, joints, main);
  }
  const int branches = m.Count();
  for (int k = 0; k < branches; ++k) {
    const auto i = which + 20u + 8u * static_cast<uint32_t>(k);
    const std::size_t joint =
        1 + static_cast<std::size_t>(k) % (joints.size() - 2);
    if (static_cast<float>(joint) >
        shown * static_cast<float>(joints.size() - 1)) {
      continue;
    }
    const Vector3 root = joints[joint];
    const float side = joint % 2 == 1 ? 1.0f : -1.0f;
    const float away = side * (1.5f + 3.0f * m.Random(i, 2)) *
                       (m.Random(which, 10) < 0.5f ? 1.0f : -1.0f);
    const float down = 1.5f + 3.0f * m.Random(i, 3);
    Vector3 end = Along(root, canvas.right, away);
    end.y -= std::min(down, 0.8f * (root.y - m.at.y));
    DrawBolt(m, canvas, Zigzag(m, canvas, root, end, 0.4f, 3, i),
             {.top = 0.42f * thick,
              .bottom = 0.06f * thick,
              .shown = shown,
              .left = std::min(1.0f, 1.2f * strong)});
  }
  // Where it lands, light rises around the foot of it.
  const float half = m.fx.size() * (1.4f + 0.8f * strong);
  canvas.strokes.Use(
      {.style = Strokes::Style::kSoft, .bright = 1.6f * m.calm, .cover = 0.0f});
  canvas.strokes.Sheet(
      Vector3Add(m.at, {0.0f, 0.4f, 0.0f}), Vector3Scale(canvas.right, half),
      Vector3Scale(canvas.up, 0.7f * half), Fade(m.Main(), shown * strong));
}

}  // namespace nanommo
