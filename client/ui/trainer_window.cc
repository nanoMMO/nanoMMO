#include "client/ui/trainer_window.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/icon.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/look.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points from the window's left.
constexpr float kPicture = 50.0f;
constexpr float kButtons = 200.0f;

// In meters, how far the player walks before the window closes.
constexpr float kLeave = 6.0f;

}  // namespace

void TrainerWindow::Open(uint32_t npc, std::string name,
                         std::vector<uint32_t> teaches) {
  npc_ = npc;
  name_ = std::move(name);
  teaches_ = std::move(teaches);
}

std::optional<protocol::Learn> TrainerWindow::Build(
    const std::vector<Figure>& figures, const protocol::World& world) {
  if (!npc_) {
    return std::nullopt;
  }
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const int level = you != figures.end() ? you->level : 0;
  if (WalkedAway(figures, *npc_, kLeave)) {
    npc_.reset();
    return std::nullopt;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2, display.y * 0.7f},
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(360.0f), 0.0f});
  bool open = true;
  BeginPanel(name_.c_str(), &open,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextWrapped("%s",
                     Tr("I can teach you these, once you're ready for them."));
  ImGui::Separator();
  std::optional<protocol::Learn> learn;
  for (const uint32_t id : teaches_) {
    const skills::Skill& skill = skills_.by_id.at(id);
    ImGui::PushID(static_cast<int>(id));
    const float top = ImGui::GetCursorPosY();
    if (looks::Drawn()) {
      const float side = Ui(kPicture);
      const ImVec2 at = ImGui::GetCursorScreenPos();
      looks::DrawSkillBlock(ImGui::GetWindowDrawList(), at,
                            {at.x + side, at.y + side},
                            {.icon = skill.look().icon()}, 0);
      ImGui::Dummy({side, side});
      ImGui::SameLine();
      ImGui::SetCursorPosY(top + (side - ImGui::GetFrameHeight()) / 2.0f);
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(NameOf(skill));
    } else {
      ImGui::AlignTextToFramePadding();
      ImGui::Text("%s  %s", Icon(skill.look().icon()).c_str(), NameOf(skill));
    }
    ImGui::SameLine(Ui(kButtons));
    if (looks::Drawn()) {
      ImGui::SetCursorPosY(top +
                           (Ui(kPicture) - ImGui::GetFrameHeight()) / 2.0f);
      ImGui::AlignTextToFramePadding();
    }
    if (std::ranges::find(world.skills(), id) != world.skills().end()) {
      ImGui::TextDisabled("%s", Tr("Known"));
    } else if (level < static_cast<int>(skill.level())) {
      ImGui::TextDisabled(
          "%s", absl::Substitute(Tr("From level $0"), skill.level()).c_str());
    } else if (GameButton("Learn", Ui(90.0f), !looks::Modern())) {
      learn.emplace();
      learn->set_npc(*npc_);
      learn->set_skill(id);
    }
    if (looks::Drawn()) {
      ImGui::SetCursorPosY(top + Ui(kPicture) + Ui(8.0f));
      ImGui::Dummy({0.0f, 0.0f});
    }
    ImGui::PopID();
  }
  EndPanel();
  if (!open) {
    npc_.reset();
  }
  return learn;
}

}  // namespace nanommo
