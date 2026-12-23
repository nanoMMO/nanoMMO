#ifndef NANOMMO_COMMON_CONTENT_GLYPHS_H_
#define NANOMMO_COMMON_CONTENT_GLYPHS_H_

#include <string_view>
#include <vector>

namespace nanommo {

/// In a unit box. x is in [-0.5, 0.5], y is 0 at the baseline.
struct GlyphPoint {
  float x = 0.0f;
  float y = 0.0f;
};

/// Polyline of one stroke.
using GlyphStroke = std::vector<GlyphPoint>;

/// Strokes of a Greek capital letter in UTF-8, or nullptr if unsupported.
const std::vector<GlyphStroke>* FindGlyph(std::string_view letter);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_GLYPHS_H_
