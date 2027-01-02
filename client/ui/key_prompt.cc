#include "client/ui/key_prompt.h"

#include <cmath>
#include <string>

#include <imgui.h>
#include "absl/strings/str_cat.h"

#include "client/i18n/translations.h"
#include "client/platform/key_table.h"
#include "client/ui/key_names.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"
#include "client/ui/told.h"

namespace nanommo {

namespace {

constexpr float kPromptSize = 19.0f;

constexpr ImGuiWindowFlags kPrompt =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
    ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

}  // namespace

bool DrawKeyPrompt(const char* id, const std::string& verb,
                   const std::string& what, Vector2 under, bool touch) {
  ImFont* bold = GetFonts().bold;
  ImFont* plain = GetFonts().text;
  const float size = Ui(kPromptSize);
  const ImVec2 verb_extent = looks::Extent(bold, size, verb);
  const ImVec2 what_extent = looks::Extent(plain, size, what);
  const std::string key = KeyName(Action::kUse);
  const ImVec2 letter = looks::Extent(bold, Ui(15.0f), key);
  const float cap = touch ? 0.0f : letter.x + Ui(9.0f);
  const float gap = Ui(9.0f);
  const float wide =
      cap + (cap > 0.0f ? gap : 0.0f) + verb_extent.x + gap + what_extent.x;
  const ImVec2 pad =
      touch ? ImVec2{Ui(18.0f), Ui(13.0f)} : ImVec2{Ui(10.0f), Ui(6.0f)};
  const ImVec2 max{std::round(under.x + wide / 2.0f + pad.x),
                   std::round(under.y)};
  const ImVec2 min{std::round(under.x - wide / 2.0f - pad.x),
                   std::round(under.y - verb_extent.y - 2.0f * pad.y)};
  TellHint(touch ? absl::StrCat(verb, " ", what)
                 : absl::StrCat(key, ", ", verb, " ", what));
  ImGui::SetNextWindowPos(min);
  ImGui::SetNextWindowSize({max.x - min.x, max.y - min.y});
  ImGui::Begin(id, nullptr, kPrompt);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImGui::SetCursorScreenPos(min);
  const bool clicked =
      ImGui::InvisibleButton("##do", {max.x - min.x, max.y - min.y});
  const bool hovered = ImGui::IsItemHovered();
  if (hovered) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  }
  draw->PushClipRectFullScreen();
  if (touch) {
    DrawPanel(draw, min, max, 0.85f);
  } else {
    looks::Dusk(min, max, 0.55f);
  }
  float x = min.x + pad.x;
  const float y = min.y + pad.y;
  if (cap > 0.0f) {
    looks::DrawKeyCap(draw, {x, y + (verb_extent.y - letter.y) / 2.0f}, key,
                      533);
    x += cap + gap;
  }
  looks::WriteOver(draw, bold, size, {x, y},
                   hovered ? looks::kVermilion : looks::kChalk, verb);
  x += verb_extent.x + gap;
  looks::WriteOver(draw, plain, size, {x, y}, looks::kAsh, what);
  draw->PopClipRect();
  ImGui::End();
  return clicked;
}

bool KeyedButton(const char* label, bool touch, float width) {
  const bool clicked = GameButton(label, width, true);
  if (!touch) {
    const std::string key = KeyName(Action::kUse);
    const ImVec2 corner = ImGui::GetItemRectMin();
    looks::DrawKeyCap(ImGui::GetWindowDrawList(),
                      {corner.x - Ui(4.0f), corner.y - Ui(6.0f)}, key, 533);
    TellHint(absl::StrCat(key, ", ", Tr(label)));
  }
  return clicked;
}

}  // namespace nanommo
