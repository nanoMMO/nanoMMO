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

// Elliptical arc. Degrees counterclockwise from +x.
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

GlyphStroke Then(GlyphStroke first, const GlyphStroke& second) {
  first.insert(first.end(), second.begin(), second.end());
  return first;
}

std::map<std::string, std::vector<GlyphStroke>, std::less<>> Glyphs() {
  std::map<std::string, std::vector<GlyphStroke>, std::less<>> glyphs;
  using S = GlyphStroke;
  glyphs["Γ"] = {S{{-0.3f, 0.0f}, {-0.3f, 1.0f}, {0.4f, 1.0f}}};
  glyphs["Δ"] = {S{{0.0f, 1.0f}, {-0.45f, 0.0f}, {0.45f, 0.0f}, {0.0f, 1.0f}}};
  glyphs["Θ"] = {Arc(0.0f, 0.5f, 0.4f, 0.5f, 90.0f, 450.0f),
                 S{{-0.22f, 0.5f}, {0.22f, 0.5f}}};
  glyphs["Λ"] = {S{{-0.45f, 0.0f}, {0.0f, 1.0f}, {0.45f, 0.0f}}};
  glyphs["Ξ"] = {S{{-0.4f, 1.0f}, {0.4f, 1.0f}},
                 S{{-0.25f, 0.5f}, {0.25f, 0.5f}},
                 S{{-0.4f, 0.0f}, {0.4f, 0.0f}}};
  glyphs["Π"] = {S{{-0.45f, 1.0f}, {0.45f, 1.0f}},
                 S{{-0.3f, 1.0f}, {-0.3f, 0.0f}},
                 S{{0.3f, 1.0f}, {0.3f, 0.0f}}};
  glyphs["Σ"] = {S{
      {0.4f, 1.0f}, {-0.4f, 1.0f}, {0.05f, 0.5f}, {-0.4f, 0.0f}, {0.4f, 0.0f}}};
  glyphs["Φ"] = {Arc(0.0f, 0.5f, 0.42f, 0.27f, 90.0f, 450.0f),
                 S{{0.0f, 1.0f}, {0.0f, 0.0f}}};
  glyphs["Ψ"] = {Then(Then(S{{-0.42f, 0.95f}},
                           Arc(0.0f, 0.62f, 0.42f, 0.3f, 180.0f, 360.0f)),
                      S{{0.42f, 0.95f}}),
                 S{{0.0f, 1.0f}, {0.0f, 0.0f}}};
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
