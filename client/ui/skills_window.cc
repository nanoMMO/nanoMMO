#include "client/ui/skills_window.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/icon.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points, at a scale of one.
constexpr float kRow = 60.0f;
constexpr float kSlot = 48.0f;

// A small brass box with the key the skill's on, as the bar writes it.
void DrawKey(ImDrawList* draw, ImVec2 right_middle, const std::string& key) {
  ImFont* font = GetFonts().bold;
  const float size = Ui(13.0f);
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, key.c_str());
  const ImVec2 pad = Ui(ImVec2{7.0f, 3.0f});
  const ImVec2 max{right_middle.x, right_middle.y + extent.y / 2.0f + pad.y};
  const ImVec2 min{max.x - extent.x - 2.0f * pad.x,
                   right_middle.y - extent.y / 2.0f - pad.y};
  draw->AddRectFilled(min, max, Faded(colors::kNight, 0.8f));
  draw->AddRect(min, max, colors::kBrass, 0.0f, 0, std::max(1.0f, Ui(1.0f)));
  draw->AddText(font, size, {min.x + pad.x, min.y + pad.y}, colors::kGoldLight,
                key.c_str());
}

}  // namespace

void SkillsWindow::Open(const std::vector<uint32_t>& fresh) {
  visible_ = true;
  fresh_.insert(fresh.begin(), fresh.end());
}

void SkillsWindow::Build(Hotbar& hotbar, const protocol::World& world) {
  if (!visible_) {
    fresh_.clear();
    return;
  }
  ImGui::SetNextWindowSize(Ui(ImVec2{440.0f, 480.0f}), ImGuiCond_Appearing);
  ImGui::SetNextWindowSizeConstraints(Ui(ImVec2{360.0f, 260.0f}),
                                      Ui(ImVec2{800.0f, 900.0f}));
  if (!BeginPanel("Skills", &visible_, ImGuiWindowFlags_NoSavedSettings)) {
    EndPanel();
    return;
  }
  const std::vector<const skills::Skill*> learnt = hotbar.Learnt(world);
  if (learnt.empty()) {
    ImGui::TextDisabled("%s", Tr("Trainers teach skills, and they go here."));
  }
  const ImGuiPayload* payload = ImGui::GetDragDropPayload();
  DraggedSkill from;
  const bool dragging =
      payload != nullptr && payload->IsDataType(kSkillPayload);
  if (dragging) {
    std::memcpy(&from, payload->Data, sizeof(from));
  }
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float row = Ui(kRow);
  const float slot = Ui(kSlot);
  const auto row_of = [&](const skills::Skill* skill) {
    ImGui::PushID(static_cast<int>(skill->id()));
    const float width = ImGui::GetContentRegionAvail().x;
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 max{min.x + width, min.y + row};
    const bool tapped = ImGui::InvisibleButton("##skill", {width, row});
    const bool hovered = ImGui::IsItemHovered();
    if ((tapped && TouchScreen()) ||
        (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))) {
      hotbar.Add(skill->id());
    }
    const float top = min.y + (row - slot) / 2.0f;
    const ImVec2 icon_min{min.x + Ui(4.0f), top};
    const ImVec2 icon_max{icon_min.x + slot, top + slot};
    if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
      const ImVec2 down = ImGui::GetIO().MouseClickedPos[ImGuiMouseButton_Left];
      const DraggedSkill dragged{
          .slot = -1,
          .skill = skill->id(),
          .grab = {std::clamp(down.x - icon_min.x, 0.0f, slot),
                   std::clamp(down.y - icon_min.y, 0.0f, slot)}};
      ImGui::SetDragDropPayload(kSkillPayload, &dragged, sizeof(dragged),
                                ImGuiCond_Once);
      ImGui::EndDragDropSource();
    }
    const bool source = dragging && from.slot < 0 && from.skill == skill->id();
    const bool fresh = fresh_.contains(skill->id());
    if (fresh) {
      // A new one glows from the left, as a picked tab does.
      draw->AddRectFilledMultiColor(
          min, max, Faded(colors::kGold, 0.18f), Faded(colors::kGold, 0.0f),
          Faded(colors::kGold, 0.0f), Faded(colors::kGold, 0.18f));
    } else if (hovered && !dragging) {
      draw->AddRectFilled(min, max, Faded(colors::kGoldDark, 0.12f));
    }
    const ImU32 color = SkillColor(*skill);
    const std::string icon = Icon(skill->look().icon());
    DrawSlot(draw, icon_min, icon_max,
             hovered && !dragging ? colors::kGold : 0);
    DrawSlotIcon(draw, icon_min, icon_max, icon.c_str(), color,
                 source ? 0.25f : 1.0f);
    if (source) {
      DrawDragged(icon.c_str(), color, Ui(54.0f), from.grab);
    }
    // Its name, and under it what it is, beside the key it's on.
    const std::optional<std::string> key = hotbar.KeyOf(skill->id());
    const float text_x = icon_max.x + Ui(12.0f);
    const float key_room = Ui(48.0f);
    const float wrap = max.x - text_x - key_room;
    const Fonts& fonts = GetFonts();
    const std::string name = NameOf(*skill);
    draw->AddText(fonts.bold, Ui(17.0f), {text_x, top + Ui(2.0f)},
                  fresh ? colors::kGoldLight : colors::kGold, name.c_str());
    if (fresh) {
      const float after =
          fonts.bold->CalcTextSizeA(Ui(17.0f), FLT_MAX, 0.0f, name.c_str()).x;
      draw->AddText(fonts.bold, Ui(12.0f),
                    {text_x + after + Ui(8.0f), top + Ui(6.0f)}, colors::kEmber,
                    Tr("New"));
    }
    const std::string line = SkillLine(*skill);
    draw->AddText(ImGui::GetFont(), Ui(14.0f), {text_x, top + Ui(24.0f)},
                  colors::kMuted, line.c_str(), nullptr, wrap);
    if (key) {
      DrawKey(draw, {max.x - Ui(6.0f), (min.y + max.y) / 2.0f}, *key);
    }
    ImGui::PopID();
  };
  for (const skills::Skill* skill : learnt) {
    row_of(skill);
  }
  // The emotes, which each player knows, and which go on the bar as skills
  // do.
  if (!hotbar.emotes().empty()) {
    ImGui::SeparatorText(Tr("Emotes"));
    for (const auto& [id, emote] : hotbar.emotes()) {
      row_of(&emote);
    }
  }
  EndPanel();
}

}  // namespace nanommo
