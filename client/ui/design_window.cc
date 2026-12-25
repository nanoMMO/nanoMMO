#include "client/ui/design_window.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/icon.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/pages.h"
#include "client/ui/theme.h"
#include "server/world/world.h"

namespace nanommo {

namespace {

constexpr std::size_t kLongestName = 20;

constexpr float kWide = 360.0f;

constexpr std::array<std::pair<skills::Part::Kind, const char*>, 3> kKinds = {{
    {skills::Part::SHAPE, N_("Shape")},
    {skills::Part::ELEMENT, N_("Element")},
    {skills::Part::MODIFIER, N_("Modifier")},
}};

bool HasRoomForPreview() {
  constexpr float kTall = 780.0f;
  return ImGui::GetIO().DisplaySize.y >= Ui(kTall);
}

void Offer(const char* name, int& picked, int value) {
  if (looks::DrawOption(name, picked == value)) {
    picked = value;
  }
}

}  // namespace

std::string SuggestedName(const skills::Part& shape,
                          const skills::Part& element,
                          const skills::Part* modifier) {
  if (modifier == nullptr) {
    return absl::StrCat(element.name(), " ", shape.name());
  }
  const std::string short_name =
      absl::StrCat(shape.name(), " of ", modifier->name());
  std::string name = absl::StrCat(element.name(), " ", short_name);
  return name.size() <= kLongestName ? name : short_name;
}

uint32_t DesignWindow::Picked() const {
  const uint32_t id = DesignedId(static_cast<uint32_t>(picked_[0]),
                                 static_cast<uint32_t>(picked_[1]),
                                 static_cast<uint32_t>(picked_[2]));
  return skills_.designs.contains(id) ? id : 0;
}

void DesignWindow::Render(const Renderer& renderer, const Content& content) {
  if (!open_ || !HasRoomForPreview()) {
    return;
  }
  if (!preview_) {
    preview_.emplace(content);
  }
  preview_->Show(Picked());
  // Two pixels per point, as on a Retina screen.
  preview_->Render(renderer, GetFrameTime(),
                   static_cast<int>(2.0f * Ui(kWide)));
}

std::optional<protocol::Design> DesignWindow::Build(
    const std::vector<Figure>& figures, const protocol::World& world) {
  if (!open_) {
    return std::nullopt;
  }
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const int level = you != figures.end() ? you->level : 0;
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2, display.y / 2}, ImGuiCond_Appearing,
                          {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(kWide), 0.0f});
  BeginPanel("Design a skill", &open_,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  // On a short screen this scrolls, above the button.
  const bool tight = display.y < Ui(600.0f);
  if (tight) {
    ImGui::BeginChild("##parts", {0.0f, display.y - Ui(175.0f)},
                      ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
  }
  if (preview_ && HasRoomForPreview()) {
    const float wide = ImGui::GetContentRegionAvail().x;
    ImGui::Image(static_cast<ImTextureID>(preview_->texture().id),
                 {wide, wide / SkillPreview::kShape}, {0.0f, 1.0f},
                 {1.0f, 0.0f});
  }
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
  const auto made = skills_.designs.find(Picked());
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
  std::string suggested;
  if (made != skills_.designs.end()) {
    const auto modifier = skills_.parts.find(static_cast<uint32_t>(picked_[2]));
    suggested = SuggestedName(
        skills_.parts.at(static_cast<uint32_t>(picked_[0])),
        skills_.parts.at(static_cast<uint32_t>(picked_[1])),
        modifier != skills_.parts.end() ? &modifier->second : nullptr);
  }
  ImGui::SeparatorText(Tr("Its name"));
  ImGui::SetNextItemWidth(-FLT_MIN);
  const bool entered = TextField("##name", suggested.c_str(), name_,
                                 ImGuiInputTextFlags_EnterReturnsTrue);
  const std::size_t designs = world.designs().size();
  const std::size_t left =
      World::kMostDesigns - std::min(designs, World::kMostDesigns);
  const bool known =
      made != skills_.designs.end() && world.designs().contains(made->first);
  if (known) {
    ImGui::TextWrapped("%s", Tr("You've designed that skill already."));
  } else if (left == 0) {
    ImGui::TextWrapped("%s",
                       Tr("You have as many designed skills as you can keep."));
  } else {
    ImGui::TextWrapped(
        "%s", absl::Substitute(TrN("You can design $0 more skill.",
                                   "You can design $0 more skills.", left),
                               left)
                  .c_str());
  }
  if (tight) {
    looks::ShowMore();
    ImGui::EndChild();
  }
  const bool ready = made != skills_.designs.end() && !known && left > 0;
  std::optional<protocol::Design> design;
  if ((GameButton("Design", -1.0f, true, ready) || entered) && ready) {
    design.emplace();
    for (const int part : picked_) {
      if (part != 0) {
        design->add_parts(static_cast<uint32_t>(part));
      }
    }
    design->set_name(name_[0] != '\0' ? name_.data() : suggested);
  }
  EndPanel();
  return design;
}

}  // namespace nanommo
