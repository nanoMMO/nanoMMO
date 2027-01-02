#include "client/figures/sigil.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <raymath.h>

#include "client/figures/growth.h"
#include "common/content/glyphs.h"

namespace nanommo {

namespace {

constexpr std::array<const char*, 6> kLetters = {"Ω", "Σ", "Ψ", "Λ", "Φ", "Δ"};

class Sigil {
 public:
  Sigil(const Moment& m, Canvas& canvas)
      : m_(m),
        canvas_(canvas),
        radius_(m.fx.size()),
        done_(m.Done()),
        gone_(m.Gone()) {}

  void Draw() const {
    DrawShade();
    const float wider = 1.0f + 0.22f * EaseOut(gone_);
    const float left = 1.0f - Smooth(gone_);
    const float outer = Share(0.0f, 0.3f);
    DrawRing(radius_ * wider, outer, 0.6f, {.wide = 0.13f, .left = left});
    DrawRing(0.9f * radius_ * wider, Share(0.06f, 0.36f), 3.9f,
             {.wide = 0.06f, .left = left});
    DrawLetters(wider, left);
    // What the caster stands in goes up around them at the end.
    const float lift = 2.0f * EaseIn(std::min(1.4f * gone_, 1.0f));
    const float inner = 0.62f * radius_ * (1.0f - 0.35f * gone_);
    DrawRing(inner, Share(0.2f, 0.5f), 2.2f,
             {.wide = 0.09f, .lift = lift, .left = left});
    DrawStar(inner, lift, left);
    DrawCurtain(radius_ * wider, outer, left);
  }

 private:
  struct Line {
    float wide = 0.1f;
    float lift = 0.0f;
    float left = 1.0f;
  };

  float Share(float from, float to) const {
    return Smooth(std::clamp((done_ - from) / (to - from), 0.0f, 1.0f));
  }

  Vector3 On(Vector2 at, float lift) const {
    constexpr float kClear = 0.09f;
    return OnGround(canvas_.terrain, m_.at, at, kClear + lift);
  }

  void PaintLight(const std::vector<Vector3>& line, const Line& how,
                  float bright, float to = 1.0f) const {
    PaintLine(canvas_, line,
              {.style = Strokes::Style::kSpark,
               .wide = 2.4f * how.wide,
               .color = m_.Main(),
               .bright = bright * m_.calm,
               .cover = 0.35f,
               .full = 0.04f,
               .to = to,
               .left = how.left,
               .flat = how.lift < 0.3f});
  }

  /// Dark ground under it, which the light stands out from.
  void DrawShade() const {
    constexpr int kSides = 28;
    constexpr std::array<float, 4> kOut = {0.0f, 0.4f, 0.75f, 1.0f};
    const float left = Share(0.0f, 0.25f) * (1.0f - Smooth(gone_));
    canvas_.strokes.Use({.style = Strokes::Style::kSoft,
                         .bright = 0.0f,
                         .cover = 0.75f,
                         .hides = true});
    const auto corner = [&](int side, float out) {
      const float turn = 2.0f * PI * static_cast<float>(side) / kSides;
      const Vector2 at{out * std::cos(turn), out * std::sin(turn)};
      Vector3 on = On(Vector2Scale(at, 1.35f * radius_), -0.05f);
      return Strokes::Corner{on, at.x, at.y, Fade(BLACK, left)};
    };
    for (int side = 0; side < kSides; ++side) {
      for (std::size_t i = 1; i < kOut.size(); ++i) {
        canvas_.strokes.Quad(corner(side, kOut[i - 1]), corner(side, kOut[i]),
                             corner(side + 1, kOut[i - 1]),
                             corner(side + 1, kOut[i]));
      }
    }
  }

  void DrawRing(float radius, float drawn, float first, const Line& how) const {
    constexpr int kSides = 60;
    if (drawn <= 0.0f) {
      return;
    }
    std::vector<Vector3> line;
    line.reserve(kSides + 1);
    for (int side = 0; side <= kSides; ++side) {
      const float turn = first + 2.0f * PI * static_cast<float>(side) / kSides;
      line.push_back(
          On({radius * std::cos(turn), radius * std::sin(turn)}, how.lift));
    }
    PaintLight(line, how, 1.5f, drawn);
  }

  void DrawLetters(float wider, float left) const {
    constexpr int kCount = 12;
    const float middle = 0.76f * radius_ * wider;
    const float tall = 0.17f * radius_;
    for (int k = 0; k < kCount; ++k) {
      const float from = 0.14f + 0.6f * static_cast<float>(k) / kCount;
      const float shown = Share(from, from + 0.08f);
      const std::vector<GlyphStroke>* glyph =
          FindGlyph(kLetters[static_cast<std::size_t>(k) % kLetters.size()]);
      if (shown <= 0.0f || glyph == nullptr) {
        continue;
      }
      const float turn =
          2.0f * PI * static_cast<float>(k) / kCount - 0.45f * m_.age;
      const Vector2 out{std::cos(turn), std::sin(turn)};
      const Vector2 aside{-out.y, out.x};
      // It flares as it appears.
      const float flare =
          1.0f + 1.4f * std::exp(-6.0f * (done_ - from) * (m_.span + 0.1f));
      for (const GlyphStroke& stroke : *glyph) {
        std::vector<Vector3> line;
        for (const GlyphPoint& point : stroke) {
          const float up = tall * (point.y - 0.5f);
          line.push_back(On(Vector2Add(Vector2Scale(out, middle + up),
                                       Vector2Scale(aside, tall * point.x)),
                            0.0f));
        }
        PaintLight(line, {.wide = 0.045f, .left = left * shown}, 1.5f * flare);
      }
    }
  }

  void DrawStar(float radius, float lift, float left) const {
    constexpr int kPoints = 8;
    constexpr float kQuick = 0.09f;
    const std::vector<Vector2> corners = StarPolygon(kPoints, 3);
    const float turned = 0.6f * m_.age;
    for (std::size_t e = 0; e + 1 < corners.size(); ++e) {
      const float share =
          static_cast<float>(e + 1) / static_cast<float>(corners.size());
      const float at =
          e < m_.blows.size() ? m_.blows[e] : m_.now - m_.age + m_.span * share;
      const float since = m_.now - at;
      const float to = std::clamp(since / kQuick + 1.0f, 0.0f, 1.0f);
      if (to <= 0.0f) {
        continue;
      }
      const Vector2 a = Vector2Rotate(Vector2Scale(corners[e], radius), turned);
      const Vector2 b =
          Vector2Rotate(Vector2Scale(corners[e + 1], radius), turned);
      std::vector<Vector3> line;
      for (int j = 0; j <= 6; ++j) {
        line.push_back(
            On(Vector2Lerp(a, b, static_cast<float>(j) / 6.0f), lift));
      }
      const float flare = std::exp(-std::max(since, 0.0f) / 0.1f);
      PaintLight(line, {.wide = 0.07f, .lift = lift, .left = left},
                 1.3f + 1.8f * flare, to);
    }
  }

  /// Light that stands up from the outer ring, more of it with each blow.
  void DrawCurtain(float radius, float drawn, float left) const {
    constexpr int kSides = 48;
    float struck = 0.0f;
    float flare = 0.0f;
    for (const float at : m_.blows) {
      if (m_.now >= at) {
        struck += 1.0f / static_cast<float>(m_.blows.size());
        flare = std::exp(-(m_.now - at) / 0.12f);
      }
    }
    const float tall = (0.25f + 0.75f * struck + 0.3f * flare) *
                       (1.0f + 1.2f * EaseOut(gone_));
    const float light = 0.55f * left * drawn;
    canvas_.strokes.Use({.style = Strokes::Style::kGlow,
                         .bright = 0.8f * m_.calm,
                         .cover = 0.0f});
    const auto rise = [&](int side) {
      const float turn = 2.0f * PI * static_cast<float>(side) / kSides;
      const float wave = 0.5f + 0.5f * std::sin(5.0f * turn + 4.0f * m_.now) *
                                    std::sin(3.0f * turn - 2.6f * m_.now);
      return tall * (0.45f + 0.75f * wave);
    };
    const auto foot = [&](int side) {
      const float turn = 2.0f * PI * static_cast<float>(side) / kSides;
      return On({radius * std::cos(turn), radius * std::sin(turn)}, -0.04f);
    };
    for (int side = 0; side < kSides; ++side) {
      const Vector3 a = foot(side);
      const Vector3 b = foot(side + 1);
      const Vector3 over{0.0f, rise(side), 0.0f};
      const Vector3 next{0.0f, rise(side + 1), 0.0f};
      canvas_.strokes.Quad({a, 0, 0, Fade(m_.Main(), light)},
                           {b, 0, 0, Fade(m_.Main(), light)},
                           {Vector3Add(a, over), 0, 1, Fade(m_.Main(), 0.0f)},
                           {Vector3Add(b, next), 0, 1, Fade(m_.Main(), 0.0f)});
    }
  }

  const Moment& m_;
  Canvas& canvas_;
  float radius_;
  float done_;
  float gone_;
};

}  // namespace

void DrawSigil(const Moment& m, Canvas& canvas) { Sigil(m, canvas).Draw(); }

}  // namespace nanommo
