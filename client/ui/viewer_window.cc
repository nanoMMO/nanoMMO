#include "client/ui/viewer_window.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_format.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/pages.h"
#include "client/ui/theme.h"
#include "common/content/items.h"
#include "common/content/skills.h"
#include "common/terrain/lands.h"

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

constexpr std::array<std::pair<protocol::Weather, const char*>, 7> kWeathers = {
    {
        {protocol::WEATHER_CLEAR, N_("Clear")},
        {protocol::WEATHER_CLOUDY, N_("Clouds")},
        {protocol::WEATHER_RAIN, N_("Rain")},
        {protocol::WEATHER_STORM, N_("Storm")},
        {protocol::WEATHER_MIST, N_("Mist")},
        {protocol::WEATHER_ASH, N_("Ash")},
        {protocol::WEATHER_FIRE, N_("Fire")},
    }};

constexpr std::array<int, 8> kHours = {0, 6, 8, 10, 12, 16, 18, 21};

/// Those for a character, and not for a rod or for the swings of creatures.
bool Fights(const skills::Effect& effect) {
  return effect.weapon() || effect.damage() > 0 || effect.heal() > 0;
}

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
  BuildPages();
  ImGui::SetNextItemWidth(-FLT_MIN);
  TextField("##search", Tr("Search"), search_);
  if (!viewer.problem().empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, colors::kEmber);
    ImGui::TextWrapped("%s", viewer.problem().c_str());
    ImGui::PopStyleColor();
  }
  BuildList(viewer);
  const float top = ImGui::GetCursorPosY();
  const auto& kinds = viewer.content().monsters.kinds;
  if (const auto kind = kinds.find(viewer.kind()); kind != kinds.end()) {
    if (viewer.character() == nullptr) {
      BuildCreature(viewer, kind->second);
    } else {
      ImGui::SeparatorText(Tr("Character"));
      ImGui::TextUnformatted(
          absl::Substitute(Tr("Strikes the $0"), NameOf(kind->second)).c_str());
      BuildMotions(viewer);
    }
  }
  BuildPlaying(viewer);
  foot_ = ImGui::GetCursorPosY() - top + ImGui::GetStyle().ItemSpacing.y;
  EndPanel(false);
}

void ViewerWindow::BuildPages() {
  constexpr std::array<std::pair<Page, const char*>, 5> kPages = {{
      {Page::kCreatures, N_("Creatures")},
      {Page::kItems, N_("Items")},
      {Page::kSkills, N_("Skills")},
      {Page::kEmotes, N_("Emotes")},
      {Page::kLand, N_("Land")},
  }};
  for (const auto& [page, name] : kPages) {
    if (Option(Tr(name), page_ == page)) {
      page_ = page;
    }
  }
  ImGui::NewLine();
}

void ViewerWindow::BuildMotions(Viewer& viewer) {
  for (const auto& [motion, name] : kMotions) {
    if (Option(Tr(name), viewer.motion() == motion && !viewer.variant())) {
      viewer.Play(motion);
    }
  }
  ImGui::NewLine();
}

void ViewerWindow::BuildCreature(Viewer& viewer, const monsters::Kind& kind) {
  ImGui::SeparatorText(NameOf(kind));
  ImGui::TextUnformatted(
      absl::Substitute(Tr("Level $0, $1 health, $2 m tall"), kind.level(),
                       kind.max_health(),
                       absl::StrFormat("%.1f", kind.look().height()))
          .c_str());
  BuildMotions(viewer);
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
  if (page_ != Page::kLand && Option(Tr("Grass"), grass_)) {
    grass_ = !grass_;
  }
  ImGui::NewLine();
}

bool ViewerWindow::Listed(const char* name) const {
  return absl::StrContainsIgnoreCase(name, search_.data());
}

void ViewerWindow::BuildList(Viewer& viewer) {
  ImGui::BeginChild("##list", {0.0f, -foot_}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoScrollbar);
  switch (page_) {
    case Page::kCreatures:
      BuildKinds(viewer);
      break;
    case Page::kItems:
      BuildItems(viewer);
      break;
    case Page::kSkills:
      BuildSkills(viewer);
      break;
    case Page::kEmotes:
      BuildEmotes(viewer);
      break;
    case Page::kLand:
      BuildLand(viewer);
      break;
  }
  looks::ShowMore();
  ImGui::EndChild();
}

void ViewerWindow::BuildKinds(Viewer& viewer) const {
  std::vector<const monsters::Kind*> shown;
  for (const auto& [id, kind] : viewer.content().monsters.kinds) {
    if (Listed(NameOf(kind))) {
      shown.push_back(&kind);
    }
  }
  std::ranges::sort(shown, {}, [](const monsters::Kind* kind) {
    return std::string_view(NameOf(*kind));
  });
  for (const monsters::Kind* kind : shown) {
    ImGui::PushID(static_cast<int>(kind->id()));
    if (looks::DrawOption(NameOf(*kind), viewer.kind() == kind->id())) {
      viewer.Pick(kind->id());
    }
    ImGui::PopID();
  }
}

void ViewerWindow::BuildItems(Viewer& viewer) const {
  for (int number = items::SLOT_MAIN_HAND; items::Slot_IsValid(number);
       ++number) {
    const auto slot = static_cast<items::Slot>(number);
    bool titled = false;
    for (const auto& [id, item] : viewer.content().items.by_id) {
      if (!item.has_equip() || !GoesIn(item, slot) || !Listed(NameOf(item))) {
        continue;
      }
      if (!std::exchange(titled, true)) {
        ImGui::SeparatorText(NameOf(slot));
      }
      ImGui::PushID(number);
      ImGui::PushID(static_cast<int>(id));
      if (looks::DrawOption(NameOf(item),
                            viewer.character() != nullptr &&
                                viewer.character()->Wears(slot, id))) {
        viewer.Wear(slot, id);
      }
      ImGui::PopID();
      ImGui::PopID();
    }
  }
}

void ViewerWindow::BuildSkills(Viewer& viewer) const {
  for (const auto& [id, skill] : viewer.content().skills.by_id) {
    if (!Fights(skill.effect()) || !Listed(NameOf(skill))) {
      continue;
    }
    ImGui::PushID(static_cast<int>(id));
    if (looks::DrawOption(NameOf(skill),
                          viewer.character() != nullptr &&
                              viewer.motion() == protocol::MOTION_SKILL &&
                              viewer.which() == id)) {
      viewer.Enter();
      viewer.Play(protocol::MOTION_SKILL, id);
    }
    ImGui::PopID();
  }
}

void ViewerWindow::BuildEmotes(Viewer& viewer) const {
  for (const auto& [id, emote] : viewer.content().emotes) {
    if (!Listed(emote.name().c_str())) {
      continue;
    }
    if (looks::DrawOption(absl::StrCat("/", emote.name()).c_str(),
                          viewer.character() != nullptr &&
                              viewer.motion() == protocol::MOTION_SKILL &&
                              viewer.which() == EmoteSkill(id))) {
      viewer.Enter();
      viewer.Play(protocol::MOTION_SKILL, EmoteSkill(id));
    }
  }
}

void ViewerWindow::BuildLand(Viewer& viewer) const {
  for (const int hour : kHours) {
    const float day = static_cast<float>(hour) / 24.0f;
    if (Option(absl::StrFormat("%d:00", hour).c_str(),
               viewer.sky().day == day)) {
      viewer.sky().day = day;
    }
  }
  ImGui::NewLine();
  for (const auto& [weather, name] : kWeathers) {
    if (Option(Tr(name), viewer.sky().weather == weather)) {
      viewer.sky().weather = weather;
      viewer.sky().strength = 1.0f;
    }
  }
  ImGui::NewLine();
  ImGui::Separator();
  for (std::size_t land = 0; land < Lands().size(); ++land) {
    const std::string name = LandName(Lands()[land].name);
    if (Listed(name.c_str()) &&
        looks::DrawOption(name.c_str(),
                          viewer.land() == static_cast<int>(land))) {
      viewer.Go(static_cast<int>(land));
    }
  }
}

}  // namespace nanommo
