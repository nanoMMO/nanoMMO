#ifndef NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_
#define NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_

#include <imgui.h>

namespace nanommo::looks {

/// A soft shadow behind text lines over the world, and a red strip behind lines
/// that name the player. Splits the draw list until End().
class Strips {
 public:
  enum class Behind { kNone, kNamed, kAll };

  Strips(ImDrawList* draw, Behind behind);

  Strips(const Strips&) = delete;
  Strips& operator=(const Strips&) = delete;

  /// Call before each line, and End() after the last.
  void Next(bool named = false);

  /// Keeps what the line has drawn up to now, such as a picture, without a
  /// shadow. Only glyphs can cast one.
  void Skip();

  void End();

 private:
  void Lay();
  void Shade(int first, int last);

  ImDrawList* draw_;
  Behind behind_;
  ImDrawListSplitter splitter_;
  // First vertex of the line, -1 before the first line.
  int first_ = -1;
  float top_ = 0.0f;
  bool named_ = false;
};

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_
