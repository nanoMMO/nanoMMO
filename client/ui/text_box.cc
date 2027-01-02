#include "client/ui/text_box.h"

#include <cstdint>
#include <span>

#include <imgui.h>
#include <imgui_internal.h>

#include "client/platform/text_field.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/parts.h"
#include "client/ui/theme.h"
#include "client/ui/told.h"

namespace nanommo {

namespace {

// Points at scale 1.
constexpr float kSides = 18.0f;
constexpr float kRidge = 3.0f;
constexpr float kLitRidge = 4.5f;

// A block with a ridge along the foot, both cut by hand.
void DrawBlock(ImVec2 min, ImVec2 max, const TextBoxLook& look, bool lit,
               bool hovered) {
  const ImU32 ground = look.ground != 0 ? look.ground : looks::kPeat;
  ImU32 edge = look.edge != 0 ? look.edge : looks::kDust;
  if (lit) {
    edge = looks::kOchre;
  } else if (hovered) {
    edge = looks::kAsh;
  }
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const uint32_t seed = looks::SeedAt(min);
  looks::Block(draw, {min.x, max.y - Ui(1.5f)},
               {max.x, max.y + Ui(lit ? kLitRidge : kRidge)}, seed + 1, edge);
  looks::Block(draw, min, max, seed, ground);
}

}  // namespace

float TextBoxHeight(TextBoxLook look) {
  return ImGui::GetFontSize() + 2.0f * Ui(look.padding);
}

bool TextBox(const char* id, const char* hint, std::span<char> text,
             ImGuiInputTextFlags flags, TextBoxLook look,
             ImGuiInputTextCallback callback, void* user_data) {
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 max{min.x + ImGui::CalcItemWidth(), min.y + TextBoxHeight(look)};
  const ImGuiID own = ImGui::GetID(id);
  const bool lit = ImGui::GetActiveID() == own ||
                   (ImGui::GetIO().NavVisible && ImGui::GetFocusID() == own);
  DrawBlock(min, max, look, lit, ImGui::GetHoveredID() == own);
  for (const ImGuiCol color : {ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered,
                               ImGuiCol_FrameBgActive, ImGuiCol_NavCursor}) {
    ImGui::PushStyleColor(color, IM_COL32_BLACK_TRANS);
  }
  ImGui::PushStyleColor(ImGuiCol_InputTextCursor, looks::kOchre);
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                      {Ui(kSides), Ui(look.padding)});
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
  const bool done = TextField(id, hint, text, flags, callback, user_data);
  TellControl();
  TellAbout(hint);
  // Once the player types, the letters would be read again with each key.
  if ((flags & ImGuiInputTextFlags_Password) == 0 && !ImGui::IsItemActive()) {
    TellAbout(text.data());
  }
  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor(5);
  return done;
}

}  // namespace nanommo
