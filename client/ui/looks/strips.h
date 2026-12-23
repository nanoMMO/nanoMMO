#ifndef NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_
#define NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_

#include <imgui.h>

namespace nanommo::looks {

/// A red strip behind the lines that name the player. Splits the draw list
/// until End().
class Strips {
 public:
  explicit Strips(ImDrawList* draw);

  Strips(const Strips&) = delete;
  Strips& operator=(const Strips&) = delete;

  /// Call before each line, and End() after the last.
  void Next(bool named = false);

  void End();

 private:
  void Lay();

  ImDrawList* draw_;
  ImDrawListSplitter splitter_;
  // First vertex of the line, -1 before the first line.
  int first_ = -1;
  float top_ = 0.0f;
  bool named_ = false;
};

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_
