#ifndef NANOMMO_CLIENT_PLATFORM_TEXT_FIELD_H_
#define NANOMMO_CLIENT_PLATFORM_TEXT_FIELD_H_

#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "client/platform/touch.h"

namespace nanommo {

class Input;

struct ShownField {
  ImGuiID id = 0;
  Box box;
  bool password = false;
  std::string hint;
  std::string text;
};

/// Fields and pending edits of the text input on a touch screen, by ImGui id.
/// The ImGui field is read-only there, and an editor outside ImGui changes the
/// text.
///
/// ```
///  TextField() --Show(ShownField)--> TextFields --shown()--> editor
///    ^                                |      ^                  |
///    +---- TakeText(), TakeEnter() ---+      +-- Typed(), Entered()
/// ```
///
/// ReadTextFields() connects the editor once per frame. It's TextBar with the
/// soft keyboard on Android, and an <input> element in a browser, see
/// ports/web/library_nanommo.js. Browsers open the keyboard only for a focus()
/// inside a touch handler, which rules out ImGui's own fields.
class TextFields {
 public:
  void Clear() { shown_.clear(); }

  void Show(ShownField field) { shown_.push_back(std::move(field)); }
  const std::vector<ShownField>& shown() const { return shown_; }

  void Typed(ImGuiID id, std::string text);

  /// Enter, or Done on a soft keyboard.
  void Entered(ImGuiID id);

  void set_editing(std::optional<ImGuiID> editing) { editing_ = editing; }
  std::optional<ImGuiID> editing() const { return editing_; }

  std::optional<std::string> TakeText(ImGuiID id);

  bool TakeEnter(ImGuiID id);

 private:
  std::vector<ShownField> shown_;
  std::map<ImGuiID, std::string> typed_;
  std::set<ImGuiID> entered_;
  std::optional<ImGuiID> editing_;
};

/// Those of the current ImGui context.
TextFields& PageFields();

/// Once per frame, after Input::Read() and before ImGui's frame.
void ReadTextFields(Input& input);

/// Draws the TextBar on Android. No-op elsewhere.
void DrawTyping();

/// ImGui::InputTextWithHint with touch support. Returns true on Enter.
bool TextField(const char* label, const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags = 0,
               ImGuiInputTextCallback callback = nullptr,
               void* user_data = nullptr);

bool TextField(TextFields& fields, bool touch, const char* label,
               const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags,
               ImGuiInputTextCallback callback = nullptr,
               void* user_data = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TEXT_FIELD_H_
