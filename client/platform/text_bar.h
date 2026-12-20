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

/// The line a phone keyboard types into in an app, as a page's bar does,
/// opening on the field a finger lifts off and writing changes back until Enter
/// or a tap elsewhere. It sits at the top, clear of the keyboard.
class TextBar {
 public:
  /// What the phone's keyboard should do after a frame.
  enum class Keyboard { kStay, kShow, kHide };

  /// One frame of it, with last frame's fields, where a finger lifted this
  /// frame, the bar's box and what was typed since, keys as ASCII. It tells the
  /// fields what was typed and which is being edited.
  Keyboard Update(TextFields& fields, std::optional<Vector2> lifted, Box box,
                  std::u32string_view typed);

  bool open() const { return field_.has_value(); }
  const std::string& text() const { return text_; }
  const std::string& hint() const { return hint_; }
  /// Whether the field hides what's typed, as a password's does.
  bool password() const { return password_; }

 private:
  void Open(const ShownField& field);
  void Close();
  // The last character off the text, whole, as a ș is two bytes of UTF-8.
  void Erase();

  std::optional<ImGuiID> field_;
  std::string text_;
  std::string hint_;
  bool password_ = false;
};

/// The bar's place on a screen of the size, across its top, inside the safe
/// area, at the interface's scale.
Box TextBarBox(Vector2 display, SafeArea safe, float scale);

/// Draws the bar in its box while it's open, over the windows, with the text,
/// or the field's hint while there's none, and a caret after it. Time is in
/// seconds, which the caret blinks by.
void DrawTextBar(const TextBar& bar, Box box, float time);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TEXT_BAR_H_
