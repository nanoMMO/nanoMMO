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

/// In points.
struct ShownField {
  ImGuiID id = 0;
  Box box;
  bool password = false;
  std::string hint;
  std::string text;
};

/// Phones open a keyboard for a focus inside a tap alone.
class TextFields {
 public:
  void Clear() { shown_.clear(); }

  void Show(ShownField field) { shown_.push_back(std::move(field)); }
  const std::vector<ShownField>& shown() const { return shown_; }

  /// The bar's text for the field.
  void Typed(ImGuiID id, std::string text);

  /// The bar's Enter, or a phone keyboard's Done.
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

TextFields& PageFields();

/// Call it once a frame, after the fingers are read and before the GUI.
void ReadTextFields();

/// On Android, as a page draws its own bar.
void DrawTyping();

/// ImGui::InputTextWithHint, typed through the bar on touch. True on Enter.
bool TextField(const char* label, const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags = 0,
               ImGuiInputTextCallback callback = nullptr,
               void* user_data = nullptr);

/// The same, with the fields and the touch screen given.
bool TextField(TextFields& fields, bool touch, const char* label,
               const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags,
               ImGuiInputTextCallback callback = nullptr,
               void* user_data = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_TEXT_FIELD_H_
