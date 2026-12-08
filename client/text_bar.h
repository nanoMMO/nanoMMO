#ifndef NANOMMO_CLIENT_TEXT_BAR_H_
#define NANOMMO_CLIENT_TEXT_BAR_H_

#include <imgui.h>
#include <raylib.h>

#include <optional>
#include <string>
#include <string_view>

#include "client/safe_area.h"
#include "client/text_field.h"
#include "client/touch.h"

namespace nanommo {

/// The line a phone's keyboard types into in an app, which has no page to keep
/// one for it. As in a page, it opens on the text field a finger lifts off,
/// with the field's text, each change goes back to the field, Enter ends the
/// field, and a tap elsewhere closes it. The game draws it across the top of
/// the screen, clear of the keyboard, which covers the bottom half where the
/// chat is.
class TextBar {
 public:
  /// What the phone's keyboard should do after a frame.
  enum class Keyboard { kStay, kShow, kHide };

  /// A frame of it. The fields are those shown last frame, lifted is where a
  /// finger lifted off the screen this frame, the box is the bar's own place,
  /// and typed is what the keyboard sent since last frame, in Unicode, with a
  /// backspace, Enter and Escape as ASCII has them. It tells the fields what
  /// was typed and which of them is being edited.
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

#endif  // NANOMMO_CLIENT_TEXT_BAR_H_
