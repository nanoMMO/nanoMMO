#include "client/ui/pop_menu.h"

#include <string>
#include <string_view>

#include <imgui.h>

#include "client/platform/device.h"
#include "client/ui/control.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/parts.h"
#include "client/ui/looks/slab.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

float Wide() { return Ui(236.0f); }

}  // namespace

PopMenu::PopMenu(const char* id) {
  looks::EnterGround(looks::Ground::kSlab);
  ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32_BLACK_TRANS);
  ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {Ui(16.0f), Ui(12.0f)});
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0.0f, 0.0f});
  open_ = ImGui::BeginPopup(id);
  if (!open_) {
    return;
  }
  // Uses the size of the last frame. ImGui hides a popup in the first one.
  const ImVec2 min = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  looks::Slab(draw, min, {min.x + size.x, min.y + size.y}, 583, 1.0f, 0.4f);
  draw->PopClipRect();
}

PopMenu::~PopMenu() {
  if (open_) {
    ImGui::EndPopup();
  }
  ImGui::PopStyleVar(3);
  ImGui::PopStyleColor();
  looks::LeaveGround();
}

void PopMenu::Title(const std::string& title, const std::string& under) {
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 at = ImGui::GetCursorScreenPos();
  looks::Say(draw, fonts.bold, Ui(20.0f), at, looks::kChalk, title);
  float tall = Ui(28.0f);
  if (!under.empty()) {
    looks::Say(draw, fonts.text, Ui(16.0f), {at.x, at.y + Ui(24.0f)},
               looks::kAsh, under);
    tall += Ui(19.0f);
  }
  looks::Hairline(draw, {at.x, at.y + tall}, {at.x + Wide(), at.y + tall},
                  Faded(looks::kChalk, 0.2f));
  ImGui::Dummy({Wide(), tall + Ui(6.0f)});
}

bool PopMenu::Line(std::string_view icon, const char* text, bool enabled) {
  const float tall = Ui(TouchScreen() ? 46.0f : 33.0f);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  ImGui::BeginDisabled(!enabled);
  const bool clicked = Control(text, {Wide(), tall});
  const bool hovered = ImGui::IsItemHovered();
  ImGui::EndDisabled();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  if (hovered) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    draw->AddRectFilled({at.x - Ui(8.0f), at.y},
                        {at.x + Wide() + Ui(8.0f), at.y + tall - Ui(1.0f)},
                        Faded(looks::kChalk, 0.1f));
    looks::DrawNick(draw, {at.x - Ui(9.0f), at.y + tall / 2.0f}, tall * 0.7f);
  }
  const ImU32 tone = !enabled  ? Faded(looks::kDust, 0.7f)
                     : hovered ? looks::kChalk
                               : looks::kAsh;
  if (!icon.empty()) {
    looks::CutOver(draw, icon, {at.x + Ui(11.0f), at.y + tall / 2.0f},
                   Ui(21.0f), tone, tone);
  }
  looks::Say(draw, GetFonts().text, Ui(18.0f),
             {at.x + Ui(32.0f), at.y + (tall - Ui(22.0f)) / 2.0f}, tone, text);
  if (clicked) {
    ImGui::CloseCurrentPopup();
  }
  return clicked;
}

}  // namespace nanommo
