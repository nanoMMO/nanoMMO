#include "client/ui/design_window.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/icon.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/pages.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr std::array<std::pair<skills::Part::Kind, const char*>, 3> kKinds = {{
    {skills::Part::SHAPE, N_("Shape")},
    {skills::Part::ELEMENT, N_("Element")},
    {skills::Part::MODIFIER, N_("Modifier")},
}};

void Offer(const char* name, int& picked, int value) {
  if (!looks::Modern()) {
    ImGui::RadioButton(name, &picked, value);
  } else if (looks::DrawOption(name, picked == value)) {
    picked = value;
  }
}

}  // namespace

std::optional<protocol::Design> DesignWindow::Build(
    const std::vector<Figure>& figures) {
  if (!open_) {
    return std::nullopt;
  }
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const int level = you != figures.end() ? you->level : 0;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2, display.y / 2}, ImGuiCond_Appearing,
                          {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(360.0f), 0.0f});
  BeginPanel("Design a skill", &open_,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  for (const auto& [kind, title] : kKinds) {
    ImGui::SeparatorText(Tr(title));
    int& picked = picked_[kind];
    if (kind == skills::Part::MODIFIER) {
      Offer(Tr("None"), picked, 0);
      ImGui::SameLine();
    }
    for (const auto& [id, part] : skills_.parts) {
      if (part.kind() != kind) {
        continue;
      }
      ImGui::PushID(static_cast<int>(id));
      ImGui::BeginDisabled(level < static_cast<int>(part.level()));
      Offer(NameOf(part), picked, static_cast<int>(id));
      ImGui::EndDisabled();
      ImGui::PopID();
      ImGui::SameLine();
    }
    ImGui::NewLine();
  }
  const auto made = skills_.designs.find(DesignedId(
      static_cast<uint32_t>(picked_[0]), static_cast<uint32_t>(picked_[1]),
      static_cast<uint32_t>(picked_[2])));
  ImGui::Separator();
  if (made == skills_.designs.end()) {
    ImGui::TextDisabled("%s", Tr("Pick a shape and an element."));
  } else {
    const skills::Effect& effect = made->second.effect();
    ImGui::TextWrapped(
        "%s  %s", Icon(made->second.look().icon()).c_str(),
        absl::Substitute(Tr("$0 damage, $1 m reach, ready again after $2 s."),
                         effect.damage(), effect.reach(),
                         static_cast<float>(made->second.cooldown_ms()) / 1000)
            .c_str());
    if (effect.burn_ms() > 0) {
      ImGui::TextWrapped(
          "%s", absl::Substitute(Tr("It burns for $0 a second, for $1 s."),
                                 effect.burn(), effect.burn_ms() / 1000)
                    .c_str());
    }
    if (effect.chill_ms() > 0) {
      ImGui::TextWrapped(
          "%s",
          absl::Substitute(Tr("It slows a monster to half speed for $0 s."),
                           effect.chill_ms() / 1000)
              .c_str());
    }
  }
  ImGui::Spacing();
  ImGui::SetNextItemWidth(-FLT_MIN);
  const bool entered = TextField("##name", Tr("Its name"), name_,
                                 ImGuiInputTextFlags_EnterReturnsTrue);
  const bool ready = made != skills_.designs.end() && name_[0] != '\0';
  std::optional<protocol::Design> design;
  if ((GameButton("Design", -1.0f, true, ready) || entered) && ready) {
    design.emplace();
    for (const int part : picked_) {
      if (part != 0) {
        design->add_parts(static_cast<uint32_t>(part));
      }
    }
    design->set_name(name_.data());
  }
  EndPanel();
  return design;
}

}  // namespace nanommo
