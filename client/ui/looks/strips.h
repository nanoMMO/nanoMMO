#ifndef NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_
#define NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_

#include <imgui.h>

namespace nanommo::looks {

/// Draws the background of text lines over the world, a soft shadow or,
/// for lines that name the player, a red strip. Splits the draw list into
/// two channels until End().
class Strips {
 public:
  enum class Behind { kNone, kNamed, kAll };

  Strips(ImDrawList* draw, Behind behind);

  Strips(const Strips&) = delete;
  Strips& operator=(const Strips&) = delete;

  /// Before each line.
  void Next(bool named = false);

  /// After the last line.
  void End();

 private:
  void Lay();
  /// Shadow for the glyphs in [first, last).
  void Shade(int first, int last);

  ImDrawList* draw_;
  Behind behind_;
  ImDrawListSplitter splitter_;
  int first_ = 0;
  float top_ = 0.0f;
  bool named_ = false;
};

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_
