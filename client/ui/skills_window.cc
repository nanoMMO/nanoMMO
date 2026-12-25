#include "client/ui/skills_window.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/ui/game_menu.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

void DrawFigure(ImDrawList* draw, const skills::Skill& skill, ImVec2 middle,
                float side, ImU32 color) {
  if (const std::string_view icon = looks::SkillIcon(skill.look().icon());
      !icon.empty()) {
    looks::CutOver(draw, icon, middle, side, color,
                   color == looks::kChalk ? looks::kAsh : color);
    return;
  }
  looks::GlyphOver(draw, skill.look().icon(), middle, side * 0.9f, color);
}

}  // namespace

bool SkillsWindow::BuildPage(const MenuPage& page, Hotbar& hotbar,
                             const protocol::World& world) {
  const Fonts& fonts = GetFonts();
  const std::vector<const skills::Skill*> learnt = hotbar.Learnt(world);
  if (front_ == 0 || hotbar.Find(front_) == nullptr) {
    front_ = learnt.empty() ? 0 : learnt.front()->id();
  }
  // The hotbar is below, except on a phone.
  const float foot = page.max.y - (page.small ? 0.0f : Ui(110.0f));
  const float wide = page.wide() * 0.6f;
  ImGui::SetCursorScreenPos(page.min);
  ImGui::BeginChild("##skills", {wide, foot - page.min.y}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoScrollbar);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  if (learnt.empty()) {
    looks::Say(draw, fonts.text, Ui(21.0f), ImGui::GetCursorScreenPos(),
               looks::kAsh, Tr("Trainers teach skills, and they go here."),
               wide);
    ImGui::Dummy({wide, Ui(60.0f)});
  }
  const ImGuiPayload* payload = ImGui::GetDragDropPayload();
  const bool dragging =
      payload != nullptr && payload->IsDataType(kSkillPayload);
  const auto grid = [&](auto&& each, float cell, float figure, float size) {
    const int across = std::max(1, static_cast<int>(wide / cell));
    const float tall = cell * (page.small ? 0.98f : 1.06f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    int index = 0;
    for (const skills::Skill* skill : each) {
      const int row = index / across;
      const ImVec2 at{origin.x + static_cast<float>(index % across) * cell,
                      origin.y + static_cast<float>(row) * tall};
      ++index;
      ImGui::PushID(static_cast<int>(skill->id()));
      ImGui::SetCursorScreenPos(at);
      const bool clicked = ImGui::InvisibleButton("##skill", {cell, tall});
      const bool hovered = ImGui::IsItemHovered();
      if ((clicked && TouchScreen()) ||
          (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))) {
        hotbar.Add(skill->id());
      }
      if ((hovered && !dragging) || clicked) {
        front_ = skill->id();
      }
      const ImVec2 middle{at.x + cell / 2.0f, at.y + figure * 0.6f};
      if (ImGui::BeginDragDropSource(
              ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
        const float half = Ui(looks::kSkillSlot) / 2.0f;
        const DraggedSkill dragged{
            .slot = -1, .skill = skill->id(), .grab = {half, half}};
        ImGui::SetDragDropPayload(kSkillPayload, &dragged, sizeof(dragged),
                                  ImGuiCond_Once);
        DrawFigure(ImGui::GetForegroundDrawList(), *skill, ImGui::GetMousePos(),
                   Ui(looks::kSkillSlot), looks::kChalk);
        ImGui::EndDragDropSource();
      }
      const bool front = front_ == skill->id();
      DrawFigure(draw, *skill, middle, figure,
                 front ? looks::kChalk : looks::kAsh);
      const std::string name = NameOf(*skill);
      ImVec2 extent = looks::Extent(fonts.bold, size, name);
      float letters = size;
      if (extent.x > cell - Ui(6.0f)) {
        letters = std::floor(size * (cell - Ui(6.0f)) / extent.x);
        extent = looks::Extent(fonts.bold, letters, name);
      }
      const float under = middle.y + figure * 0.58f;
      looks::Say(draw, front ? fonts.bold : fonts.text, letters,
                 {middle.x - extent.x / 2.0f, under},
                 front ? looks::kChalk : looks::kAsh, name);
      if (fresh_.contains(skill->id())) {
        looks::DrawNick(draw, {at.x + cell * 0.1f, middle.y}, figure * 0.4f);
      }
      ImGui::PopID();
    }
    const int rows = (index + across - 1) / across;
    ImGui::SetCursorScreenPos(
        {origin.x, origin.y + static_cast<float>(rows) * tall});
    ImGui::Dummy({1.0f, 1.0f});
  };
  if (page.small) {
    grid(learnt, wide / 5.0f, Ui(64.0f), Ui(17.0f));
  } else {
    grid(learnt, wide / 5.0f, Ui(112.0f), Ui(23.0f));
  }
  std::vector<const skills::Skill*> emotes;
  for (const auto& [id, emote] : hotbar.emotes()) {
    emotes.push_back(&emote);
  }
  if (!emotes.empty()) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    looks::Say(draw, fonts.text, Ui(17.0f), {at.x + Ui(6.0f), at.y + Ui(6.0f)},
               looks::kAsh, Tr("Emotes"));
    ImGui::SetCursorScreenPos({at.x, at.y + Ui(38.0f)});
    grid(emotes, wide / 9.0f, Ui(40.0f), Ui(17.0f));
  }
  looks::ShowMore();
  ImGui::EndChild();
  MenuPage rest = page;
  rest.min.x += page.wide() * 0.66f;
  rest.max.y = foot;
  const float under = BuildFront(rest, hotbar);
  ImGui::SetCursorScreenPos(
      {rest.min.x, std::min(under + Ui(page.small ? 10.0f : 28.0f),
                            foot - Ui(kButtonHeight))});
  return GameButton("Design a skill", Ui(200.0f));
}

float SkillsWindow::BuildFront(const MenuPage& page, Hotbar& hotbar) {
  const skills::Skill* skill = hotbar.Find(front_);
  if (skill == nullptr) {
    return page.min.y;
  }
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  // On a short screen the figure gives way to the text and the button.
  constexpr float kUnder = 230.0f;
  const float side =
      page.small ? Ui(110.0f) : std::min(page.tall() - Ui(kUnder), Ui(260.0f));
  const bool tight = side < Ui(48.0f);
  float y = page.min.y;
  if (!tight) {
    DrawFigure(draw, *skill, {page.min.x + side / 2.0f, y + side / 2.0f}, side,
               looks::kChalk);
    y += side + Ui(page.small ? 6.0f : 24.0f);
  }
  y += looks::Say(draw, fonts.title, Ui(page.small ? 28.0f : 46.0f),
                  {page.min.x, y}, looks::kChalk, NameOf(*skill), page.wide());
  y += Ui(6.0f);
  y += looks::Say(draw, fonts.text, Ui(19.0f), {page.min.x, y}, looks::kChalk,
                  SkillLine(*skill), page.wide());
  const std::optional<std::string> key = hotbar.KeyOf(front_);
  if (page.small) {
    if (key) {
      y += Ui(8.0f);
      y += looks::Say(draw, fonts.text, Ui(17.0f), {page.min.x, y}, looks::kAsh,
                      Tr("On your skill buttons."), page.wide());
    }
    return y;
  }
  if (!tight) {
    y += Ui(20.0f);
    y += looks::Say(
        draw, fonts.text, Ui(17.0f), {page.min.x, y}, looks::kAsh,
        key ? absl::Substitute(Tr("On $0. Press another number to move it."),
                               *key)
            : Tr("Drag it to the bar, or press a number to put it there."),
        page.wide());
  }
  if (Writing()) {
    return y;
  }
  if (const std::optional<int> slot = PressedHotbarKey()) {
    hotbar.Place(front_, *slot);
  }
  return y;
}

}  // namespace nanommo
