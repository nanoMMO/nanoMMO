#ifndef NANOMMO_CLIENT_UI_TEXT_BOX_H_
#define NANOMMO_CLIENT_UI_TEXT_BOX_H_

#include <span>

#include <imgui.h>

namespace nanommo {

/// Colors default to those of the window's style.
struct TextBoxLook {
  /// 0 takes ImGuiCol_FrameBg.
  ImU32 ground = 0;
  /// 0 takes ImGuiCol_Border.
  ImU32 edge = 0;
  /// Points at scale 1, over and under the text.
  float padding = 12.0f;
};

/// The height of a TextBox in the current font.
float TextBoxHeight(TextBoxLook look = {});

/// TextField() in a rounded box, whose edge turns ochre while it's typed in.
/// The next item width applies. Returns true on Enter with EnterReturnsTrue.
bool TextBox(const char* id, const char* hint, std::span<char> text,
             ImGuiInputTextFlags flags = 0, TextBoxLook look = {},
             ImGuiInputTextCallback callback = nullptr,
             void* user_data = nullptr);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TEXT_BOX_H_
