#include "client/ui/viewer_window.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/match.h"
#include "absl/strings/str_format.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/pages.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kWidth = 400.0f;
constexpr float kMargin = 16.0f;

constexpr std::array<std::pair<protocol::Motion, const char*>, 5> kMotions = {{
    {protocol::MOTION_IDLE, N_("Idle")},
    {protocol::MOTION_WALK, N_("Walk")},
    {protocol::MOTION_RUN, N_("Run")},
    {protocol::MOTION_ATTACK, N_("Attack")},
    {protocol::MOTION_DEAD, N_("Death")},
}};

constexpr std::array<std::pair<float, const char*>, 4> kSpeeds = {{
    {1.0f, "100%"},
    {0.5f, "50%"},
    {0.25f, "25%"},
    {0.1f, "10%"},
}};

bool Option(const char* name, bool picked) {
  constexpr float kRoom = 40.0f;
  if (ImGui::GetContentRegionAvail().x <
      ImGui::CalcTextSize(name).x + Ui(kRoom)) {
    ImGui::NewLine();
  }
  const bool clicked = looks::DrawOption(name, picked);
  ImGui::SameLine();
  return clicked;
}

}  // namespace

void ViewerWindow::Build(Viewer& viewer) {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x - Ui(kMargin), Ui(kMargin)},
                          ImGuiCond_Always, {1.0f, 0.0f});
  ImGui::SetNextWindowSize({Ui(kWidth), display.y - Ui(2.0f * kMargin)});
  BeginPanel("Viewer", nullptr,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings);
  ImGui::SetNextItemWidth(-FLT_MIN);
  TextField("##search", Tr("Search"), search_);
  if (!viewer.problem().empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, colors::kEmber);
    ImGui::TextWrapped("%s", viewer.problem().c_str());
    ImGui::PopStyleColor();
  }
  BuildKinds(viewer);
  const float top = ImGui::GetCursorPosY();
  const auto& kinds = viewer.content().monsters.kinds;
  if (const auto kind = kinds.find(viewer.kind()); kind != kinds.end()) {
    ImGui::SeparatorText(NameOf(kind->second));
    ImGui::TextUnformatted(
        absl::Substitute(Tr("Level $0, $1 health, $2 m tall"),
                         kind->second.level(), kind->second.max_health(),
                         absl::StrFormat("%.1f", kind->second.look().height()))
            .c_str());
    BuildMotions(viewer, kind->second);
  }
  BuildPlaying(viewer);
  foot_ = ImGui::GetCursorPosY() - top + ImGui::GetStyle().ItemSpacing.y;
  EndPanel(false);
}

void ViewerWindow::BuildMotions(Viewer& viewer, const monsters::Kind& kind) {
  for (const auto& [motion, name] : kMotions) {
    if (Option(Tr(name), viewer.motion() == motion && !viewer.variant())) {
      viewer.Play(motion);
    }
  }
  ImGui::NewLine();
  const auto& skills = viewer.content().skills.by_id;
  if (const auto swing = skills.find(kind.look().swing());
      swing != skills.end() && swing->second.look().variants_size() > 0) {
    const auto swings =
        static_cast<uint32_t>(swing->second.look().variants_size()) + 1;
    for (uint32_t number = 1; number <= swings; ++number) {
      if (Option(absl::Substitute(Tr("Swing $0"), number).c_str(),
                 viewer.variant() == number - 1)) {
        viewer.Play(protocol::MOTION_ATTACK, number);
      }
    }
    ImGui::NewLine();
  }
  if (kind.skills().empty()) {
    return;
  }
  for (const monsters::Skill& skill : kind.skills()) {
    if (Option(NameOf(kind.id(), skill),
               viewer.motion() == protocol::MOTION_SKILL &&
                   viewer.which() == skill.id())) {
      viewer.Play(protocol::MOTION_SKILL, skill.id());
    }
  }
  ImGui::NewLine();
}

void ViewerWindow::BuildPlaying(Viewer& viewer) {
  Viewer::Playing& playing = viewer.playing();
  ImGui::Separator();
  for (const auto& [speed, name] : kSpeeds) {
    if (Option(name, playing.speed == speed)) {
      playing.speed = speed;
    }
  }
  ImGui::NewLine();
  if (Option(Tr("Repeat"), playing.repeats)) {
    playing.repeats = !playing.repeats;
    viewer.Play(viewer.motion(), viewer.which());
  }
  if (Option(Tr("Pause"), playing.paused)) {
    playing.paused = !playing.paused;
  }
  if (Option(Tr("Step"), false)) {
    playing.paused = playing.steps = true;
  }
  ImGui::NewLine();
}

void ViewerWindow::BuildKinds(Viewer& viewer) {
  std::vector<const monsters::Kind*> shown;
  for (const auto& [id, kind] : viewer.content().monsters.kinds) {
    if (absl::StrContainsIgnoreCase(NameOf(kind), search_.data())) {
      shown.push_back(&kind);
    }
  }
  std::ranges::sort(shown, {}, [](const monsters::Kind* kind) {
    return std::string_view(NameOf(*kind));
  });
  ImGui::BeginChild("##kinds", {0.0f, -foot_}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoScrollbar);
  for (const monsters::Kind* kind : shown) {
    ImGui::PushID(static_cast<int>(kind->id()));
    if (looks::DrawOption(NameOf(*kind), viewer.kind() == kind->id())) {
      viewer.Pick(kind->id());
    }
    ImGui::PopID();
  }
  looks::ShowMore();
  ImGui::EndChild();
}

}  // namespace nanommo
