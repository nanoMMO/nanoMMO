#include "client/platform/text_field.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>

#include "absl/base/no_destructor.h"
#include "client/platform/device.h"

#ifdef __ANDROID__
#include <raylib.h>

#include "client/platform/input.h"
#include "client/platform/text_bar.h"
#include "client/ports/android/keyboard.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#endif

#ifdef __EMSCRIPTEN__
// The page's side, in web/library_nanommo.js. Ids go as ints, which is what
// JavaScript's numbers hold of them.
extern "C" {
void nanommo_text_fields_begin();
void nanommo_text_field(int id, float x, float y, float width, float height,
                        int password, const char* hint, const char* text);
void nanommo_text_fields_end();
int nanommo_text_editing();
int nanommo_text_take(char* text, int size);
int nanommo_text_take_enter();
}
#endif

namespace nanommo {

#ifdef __ANDROID__
namespace {

// The app's bar, and its place on the screen as it is now.
TextBar& Bar() {
  static TextBar bar;
  return bar;
}

Box BarBox() {
  return TextBarBox({static_cast<float>(GetScreenWidth()),
                     static_cast<float>(GetScreenHeight())},
                    ScreenSafeArea(), UiScale());
}

}  // namespace
#endif

void TextFields::Typed(ImGuiID id, std::string text) {
  typed_[id] = std::move(text);
}

void TextFields::Entered(ImGuiID id) { entered_.insert(id); }

std::optional<std::string> TextFields::TakeText(ImGuiID id) {
  const auto typed = typed_.find(id);
  if (typed == typed_.end()) {
    return std::nullopt;
  }
  std::string text = std::move(typed->second);
  typed_.erase(typed);
  return text;
}

bool TextFields::TakeEnter(ImGuiID id) { return entered_.erase(id) > 0; }

TextFields& PageFields() {
  static absl::NoDestructor<TextFields> fields;
  return *fields;
}

void ReadTextFields() {
  TextFields& fields = PageFields();
#ifdef __EMSCRIPTEN__
  if (TouchScreen()) {
    nanommo_text_fields_begin();
    for (const ShownField& field : fields.shown()) {
      nanommo_text_field(static_cast<int>(field.id), field.box.min.x,
                         field.box.min.y, field.box.max.x - field.box.min.x,
                         field.box.max.y - field.box.min.y, field.password,
                         field.hint.c_str(), field.text.c_str());
    }
    nanommo_text_fields_end();
    const int editing = nanommo_text_editing();
    fields.set_editing(editing != 0
                           ? std::optional(static_cast<ImGuiID>(editing))
                           : std::nullopt);
    // More than twice the longest field, the chat's 200 bytes and its zero.
    std::array<char, 512> text{};
    if (const int id = nanommo_text_take(text.data(), text.size()); id != 0) {
      fields.Typed(static_cast<ImGuiID>(id), text.data());
    }
    if (const int id = nanommo_text_take_enter(); id != 0) {
      fields.Entered(static_cast<ImGuiID>(id));
    }
  }
#elif defined(__ANDROID__)
  switch (Bar().Update(fields, TouchFingers().lifted_at(), BarBox(),
                       android::TakeTyped())) {
    case TextBar::Keyboard::kShow:
      android::ShowKeyboard();
      break;
    case TextBar::Keyboard::kHide:
      android::HideKeyboard();
      break;
    case TextBar::Keyboard::kStay:
      break;
  }
  // While the bar is open the keys are its own, and otherwise the game's.
  android::TypeWithKeys(Bar().open());
#endif
  fields.Clear();
}

void DrawTyping() {
#ifdef __ANDROID__
  DrawTextBar(Bar(), BarBox(), static_cast<float>(GetTime()));
#endif
}

bool TextField(const char* label, const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags, ImGuiInputTextCallback callback,
               void* user_data) {
  return TextField(PageFields(), TouchScreen(), label, hint, text, flags,
                   callback, user_data);
}

bool TextField(TextFields& fields, bool touch, const char* label,
               const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags, ImGuiInputTextCallback callback,
               void* user_data) {
  if (!touch) {
    return ImGui::InputTextWithHint(label, hint, text.data(), text.size(),
                                    flags, callback, user_data);
  }
  const ImGuiID id = ImGui::GetID(label);
  // What the bar has typed, cut to the field's length, as ImGui's would be.
  if (const std::optional<std::string> typed = fields.TakeText(id)) {
    const std::size_t length = std::min(typed->size(), text.size() - 1);
    std::copy_n(typed->begin(), length, text.begin());
    text[length] = '\0';
  }
  ImGui::InputTextWithHint(label, hint, text.data(), text.size(),
                           flags | ImGuiInputTextFlags_ReadOnly);
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  fields.Show({.id = id,
               .box = {.min = {min.x, min.y}, .max = {max.x, max.y}},
               .password = (flags & ImGuiInputTextFlags_Password) != 0,
               .hint = hint,
               .text = text.data()});
  return fields.TakeEnter(id);
}

}  // namespace nanommo
