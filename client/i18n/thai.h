#ifndef NANOMMO_CLIENT_I18N_THAI_H_
#define NANOMMO_CLIENT_I18N_THAI_H_

#include <string>
#include <string_view>

namespace nanommo {

/// Replaces Thai marks that would overlap, since ImGui draws a glyph per code
/// point without the font's layout tables. The replacements are unassigned code
/// points, U+0E5C to U+0E73, which only the fonts of scripts/thai_fonts.py
/// have.
///
/// ```
///   consonant   mark                       drawn as
///   any         tone over an upper vowel   raised
///   ป ฝ ฟ       tone or upper vowel        moved left of the stem
///   any         tone and sara am (น้ำ)      nikhahit, raised tone, sara aa
///   ญ ฐ         vowel below                consonant without the lower part
/// ```
std::string StackThai(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_THAI_H_
