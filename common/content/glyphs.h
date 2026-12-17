#ifndef NANOMMO_COMMON_CONTENT_GLYPHS_H_
#define NANOMMO_COMMON_CONTENT_GLYPHS_H_

#include <string_view>
#include <vector>

namespace nanommo {

/// A point of a letter, in a box a unit tall and a unit wide, with x from
/// -0.5 on the left to 0.5 on the right and y from 0 at its foot to 1 at its
/// top.
struct GlyphPoint {
  float x = 0.0f;
  float y = 0.0f;
};

/// A line the pen cuts without lifting, its points in the order it goes
/// through them, with a curve as enough short lines to look round.
using GlyphStroke = std::vector<GlyphPoint>;

/// The strokes of a Greek capital, by the letter in UTF-8, such as "Σ", in the
/// order a hand would cut them, or nullptr for a letter the table hasn't got.
/// It has Γ, Δ, Θ, Λ, Ξ, Π, Σ, Φ, Ψ and Ω, which a GLYPH fx cuts in the air.
const std::vector<GlyphStroke>* FindGlyph(std::string_view letter);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_GLYPHS_H_
