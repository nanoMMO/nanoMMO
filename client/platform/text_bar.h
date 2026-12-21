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

/// The line a phone's keyboard types into in an app, clear of the keyboard.
class TextBar {
 public:
  enum class Keyboard { kStay, kShow, kHide };

  /// lifted is where a finger lifted, and typed what came since the last frame.
  Keyboard Update(TextFields& fields, std::optional<Vector2> lifted, Box box,
                  std::u32string_view typed);

  bool open() const { return field_.has_value(); }
  const std::string& text() const { return text_; }
  const std::string& hint() const { return hint_; }
  bool password() const { return password_; }

 private:
  void Open(const ShownField& field);
  void Close();
  // The last character whole, as a ș is two bytes of UTF-8.
  void Erase();

  std::optional<ImGuiID> field_;
  std::string text_;
  std::string hint_;
  bool password_ = false;
};

/// Across the top of the safe area.
Box TextBarBox(Vector2 display, SafeArea safe, float scale);

/// Time is in seconds, for the caret to blink by.
void DrawTextBar(const TextBar& bar, Box box, float time);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TEXT_BAR_H_
