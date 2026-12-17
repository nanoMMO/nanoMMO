#include "common/content/glyphs.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// Points round an ellipse about (x, y), from one angle to another in degrees,
// anticlockwise from the right for a rising angle and clockwise for a falling
// one, a point for each 12 degrees or so.
GlyphStroke Arc(float x, float y, float wide, float tall, float from,
                float to) {
  constexpr float kStep = 12.0f;
  const int steps =
      std::max(static_cast<int>(std::ceil(std::abs(to - from) / kStep)), 2);
  GlyphStroke arc;
  arc.reserve(static_cast<std::size_t>(steps) + 1);
  for (int i = 0; i <= steps; ++i) {
    const float degrees =
        from + (to - from) * static_cast<float>(i) / static_cast<float>(steps);
    const float turn = degrees * std::numbers::pi_v<float> / 180.0f;
    arc.push_back({x + wide * std::cos(turn), y + tall * std::sin(turn)});
  }
  return arc;
}

// One stroke after another, as a pen goes on without lifting.
GlyphStroke Then(GlyphStroke first, const GlyphStroke& second) {
  first.insert(first.end(), second.begin(), second.end());
  return first;
}

std::map<std::string, std::vector<GlyphStroke>, std::less<>> Glyphs() {
  std::map<std::string, std::vector<GlyphStroke>, std::less<>> glyphs;
  using S = GlyphStroke;
  // Up the stem, and across the top.
  glyphs["Γ"] = {S{{-0.3f, 0.0f}, {-0.3f, 1.0f}, {0.4f, 1.0f}}};
  // From the top, down the left, across the foot and back up.
  glyphs["Δ"] = {S{{0.0f, 1.0f}, {-0.45f, 0.0f}, {0.45f, 0.0f}, {0.0f, 1.0f}}};
  // Round from the top, the way a hand writes an O, and the bar.
  glyphs["Θ"] = {Arc(0.0f, 0.5f, 0.4f, 0.5f, 90.0f, 450.0f),
                 S{{-0.22f, 0.5f}, {0.22f, 0.5f}}};
  glyphs["Λ"] = {S{{-0.45f, 0.0f}, {0.0f, 1.0f}, {0.45f, 0.0f}}};
  // Three bars, from the top down.
  glyphs["Ξ"] = {S{{-0.4f, 1.0f}, {0.4f, 1.0f}},
                 S{{-0.25f, 0.5f}, {0.25f, 0.5f}},
                 S{{-0.4f, 0.0f}, {0.4f, 0.0f}}};
  // The top, and the legs down from it.
  glyphs["Π"] = {S{{-0.45f, 1.0f}, {0.45f, 1.0f}},
                 S{{-0.3f, 1.0f}, {-0.3f, 0.0f}},
                 S{{0.3f, 1.0f}, {0.3f, 0.0f}}};
  // From the top right, across, into the middle, out to the foot and across.
  glyphs["Σ"] = {S{
      {0.4f, 1.0f}, {-0.4f, 1.0f}, {0.05f, 0.5f}, {-0.4f, 0.0f}, {0.4f, 0.0f}}};
  // The ring, and the stem down through it.
  glyphs["Φ"] = {Arc(0.0f, 0.5f, 0.42f, 0.27f, 90.0f, 450.0f),
                 S{{0.0f, 1.0f}, {0.0f, 0.0f}}};
  // The cup, down the left, round the bottom and up the right, and the stem.
  glyphs["Ψ"] = {Then(Then(S{{-0.42f, 0.95f}},
                           Arc(0.0f, 0.62f, 0.42f, 0.3f, 180.0f, 360.0f)),
                      S{{0.42f, 0.95f}}),
                 S{{0.0f, 1.0f}, {0.0f, 0.0f}}};
  // The left foot, round over the top from the left, and the right foot.
  glyphs["Ω"] = {Then(Then(S{{-0.45f, 0.0f}, {-0.17f, 0.0f}},
                           Arc(0.0f, 0.56f, 0.4f, 0.42f, 245.0f, -65.0f)),
                      S{{0.17f, 0.0f}, {0.45f, 0.0f}})};
  return glyphs;
}

}  // namespace

const std::vector<GlyphStroke>* FindGlyph(std::string_view letter) {
  static const auto* const kGlyphs =
      new std::map<std::string, std::vector<GlyphStroke>, std::less<>>(
          Glyphs());
  const auto found = kGlyphs->find(letter);
  return found != kGlyphs->end() ? &found->second : nullptr;
}

}  // namespace nanommo
