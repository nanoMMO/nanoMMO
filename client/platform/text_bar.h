#ifndef NANOMMO_CLIENT_PLATFORM_TEXT_BAR_H_
#define NANOMMO_CLIENT_PLATFORM_TEXT_BAR_H_

#include <optional>
#include <string>
#include <string_view>

#include <imgui.h>
#include <raylib.h>

#include "client/platform/text_field.h"
#include "client/platform/touch.h"
#include "client/ui/safe_area.h"

namespace nanommo {

/// Line editor for the soft keyboard on Android.
class TextBar {
 public:
  enum class Keyboard { kStay, kShow, kHide };

  /// Takes the position of a finger lifted in this frame and the characters
  /// typed since the last one.
  Keyboard Update(TextFields& fields, std::optional<Vector2> lifted, Box box,
                  std::u32string_view typed);

  bool open() const { return field_.has_value(); }
  const std::string& text() const { return text_; }
  const std::string& hint() const { return hint_; }
  bool password() const { return password_; }

 private:
  void Open(const ShownField& field);
  void Close();
  // Removes the last code point, not the last byte.
  void Erase();

  std::optional<ImGuiID> field_;
  std::string text_;
  std::string hint_;
  bool password_ = false;
};

/// At the top of the safe area, clear of the soft keyboard.
Box TextBarBox(Vector2 display, SafeArea safe, float scale);

/// time in seconds drives the blinking caret.
void DrawTextBar(const TextBar& bar, Box box, float time);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TEXT_BAR_H_
