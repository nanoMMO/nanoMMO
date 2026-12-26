#include "client/ui/text_box.h"

#include <algorithm>
#include <span>

#include <imgui.h>

#include "client/platform/text_field.h"
#include "client/ui/looks/carve.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Points at scale 1.
constexpr float kSides = 18.0f;
constexpr float kRadius = 13.0f;

}  // namespace

float TextBoxHeight(TextBoxLook look) {
  return ImGui::GetFontSize() + 2.0f * Ui(look.padding);
}

bool TextBox(const char* id, const char* hint, std::span<char> text,
             ImGuiInputTextFlags flags, TextBoxLook look,
             ImGuiInputTextCallback callback, void* user_data) {
  const ImVec4 ground = look.ground != 0
                            ? ImGui::ColorConvertU32ToFloat4(look.ground)
                            : ImGui::GetStyleColorVec4(ImGuiCol_FrameBg);
  const ImU32 edge = look.edge != 0 ? ImGui::GetColorU32(look.edge)
                                    : ImGui::GetColorU32(ImGuiCol_Border, 0.6f);
  for (const ImGuiCol color :
       {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive}) {
    ImGui::PushStyleColor(color, ground);
  }
  ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32_BLACK_TRANS);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                      {Ui(kSides), Ui(look.padding)});
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, Ui(kRadius));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
  const bool done = TextField(id, hint, text, flags, callback, user_data);
  ImGui::PopStyleVar(3);
  ImGui::PopStyleColor(4);
  const bool lit = ImGui::IsItemActive() ||
                   (ImGui::GetIO().NavVisible && ImGui::IsItemFocused());
  ImGui::GetWindowDrawList()->AddRect(
      ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
      lit ? ImGui::GetColorU32(looks::kOchre) : edge, Ui(kRadius), 0,
      std::max(1.0f, Ui(lit ? 2.0f : 1.0f)));
  return done;
}

}  // namespace nanommo
