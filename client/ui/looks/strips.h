#ifndef NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_
#define NANOMMO_CLIENT_UI_LOOKS_STRIPS_H_

#include <imgui.h>

namespace nanommo::looks {

/// Strips of ink behind lines of text straight over the world, as wide as the
/// words of each row, and red behind the lines that name you. It splits the
/// draw list in two until End.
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
  /// Prints those vertices round where they are in the dark, under them.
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
