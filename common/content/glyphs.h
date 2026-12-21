#ifndef NANOMMO_COMMON_CONTENT_GLYPHS_H_
#define NANOMMO_COMMON_CONTENT_GLYPHS_H_

#include <string_view>
#include <vector>

namespace nanommo {

/// In a box of one unit, with x from -0.5 to 0.5 and y from 0 at its foot.
struct GlyphPoint {
  float x = 0.0f;
  float y = 0.0f;
};

/// A line cut without lifting the pen.
using GlyphStroke = std::vector<GlyphPoint>;

/// The strokes of a Greek capital in UTF-8, or nullptr for a letter it lacks.
const std::vector<GlyphStroke>* FindGlyph(std::string_view letter);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_GLYPHS_H_
