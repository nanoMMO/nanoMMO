#ifndef NANOMMO_CLIENT_PLATFORM_TEXT_FIELD_H_
#define NANOMMO_CLIENT_PLATFORM_TEXT_FIELD_H_

#include <imgui.h>

#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "client/platform/touch.h"

namespace nanommo {

/// A field to type in, as the page is told of it on a touch screen, with its
/// place, in points, and what it shows.
struct ShownField {
  ImGuiID id = 0;
  Box box;
  bool password = false;
  std::string hint;
  std::string text;
};

/// Text fields on a touch screen. A canvas brings up no keyboard, and phones
/// open one solely for a focus inside the player's tap, which is why the page
/// focuses its own text bar as a finger lifts off a field.
class TextFields {
 public:
  /// A new frame, whose fields are shown as it goes.
  void Clear() { shown_.clear(); }

  void Show(ShownField field) { shown_.push_back(std::move(field)); }
  const std::vector<ShownField>& shown() const { return shown_; }

  /// The bar's text for the field, as it is after each change.
  void Typed(ImGuiID id, std::string text);

  /// The bar's Enter, or a phone keyboard's Done, which ends the field.
  void Entered(ImGuiID id);

  /// The field the bar is typing into, while it's open.
  void set_editing(std::optional<ImGuiID> editing) { editing_ = editing; }
  std::optional<ImGuiID> editing() const { return editing_; }

  /// The field's text from the bar, once, after it changes.
  std::optional<std::string> TakeText(ImGuiID id);

  /// Whether Enter ended the field, once.
  bool TakeEnter(ImGuiID id);

 private:
  std::vector<ShownField> shown_;
  std::map<ImGuiID, std::string> typed_;
  std::set<ImGuiID> entered_;
  std::optional<ImGuiID> editing_;
};

/// The client's, which its page talks to.
TextFields& PageFields();

/// Hands the page last frame's fields and takes what its bar typed since. Call
/// once a frame, after fingers are read and before the GUI is built. Android
/// apps have no page, and there the game keeps the bar (text_bar.h).
void ReadTextFields();

/// Draws the app's bar on Android while it's open. Once a frame, as the GUI is
/// built. A page draws its own.
void DrawTyping();

/// A text field, as ImGui::InputTextWithHint on a computer, which calls the
/// callback, when there's one, for the keys its flags ask for. On touch ImGui's
/// field shows the text while the page's bar types it, and it returns whether
/// Enter ended it, as ImGuiInputTextFlags_EnterReturnsTrue would.
bool TextField(const char* label, const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags = 0,
               ImGuiInputTextCallback callback = nullptr,
               void* user_data = nullptr);

/// The same, with the fields and whether it's a touch screen given.
bool TextField(TextFields& fields, bool touch, const char* label,
               const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags,
               ImGuiInputTextCallback callback = nullptr,
               void* user_data = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TEXT_FIELD_H_
