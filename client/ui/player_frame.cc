#include "client/ui/player_frame.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/render/picking.h"
#include "client/ui/boss_bar.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kHotbarPadding = 12.0f;

constexpr ImGuiWindowFlags kFrame =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
    ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoBringToFrontOnFocus;

float Share(int value, int most) {
  return most > 0 ? std::clamp(static_cast<float>(value) / most, 0.0f, 1.0f)
                  : 0.0f;
}

void BeginFrame(const char* name, ImVec2 min, ImVec2 max) {
  ImGui::SetNextWindowPos(min);
  ImGui::SetNextWindowSize({max.x - min.x, max.y - min.y});
  ImGui::Begin(name, nullptr, kFrame);
}

std::string About(const Figure& you) {
  return you.guild.empty()
             ? absl::Substitute(Tr("$0, level $1"), you.name, you.level)
             : absl::Substitute(Tr("$0 of $1, level $2"), you.name, you.guild,
                                you.level);
}

void ExperienceTip(const protocol::World& world) {
  if (ImGui::IsItemHovered()) {
    Tooltip(absl::Substitute(Tr("Experience: $0 / $1"), world.experience(),
                             world.next_level()));
  }
}

looks::HealthFace HealthOf(const Figure& you, const protocol::World& world) {
  return {.health = static_cast<int>(you.health),
          .most = static_cast<int>(you.max_health),
          .level = static_cast<int>(you.level),
          .experience = Share(static_cast<int>(world.experience()),
                              static_cast<int>(world.next_level()))};
}

}  // namespace

bool DrawPlayerOnTouch(const std::vector<Figure>& figures,
                       const protocol::World& world, const Box& place) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || you->level == 0) {
    return false;
  }
  const ImVec2 min{place.min.x, place.min.y};
  const ImVec2 max{place.max.x, min.y + Ui(looks::kHealthOnTouch.y)};
  const Box health{{min.x, min.y + Ui(9.0f)}, {max.x, min.y + Ui(54.0f)}};
  BeginFrame("You", min, max);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  looks::DrawHealth(draw, health, Box(),
                    {health.min.x, health.max.y - Ui(19.0f)},
                    HealthOf(*you, world));
  draw->PopClipRect();
  const bool clicked =
      ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  ImGui::End();
  return clicked;
}

float HealthTop(const Box& hotbar) {
  return hotbar.min.y + Ui(kHotbarPadding) - Ui(62.0f);
}

bool DrawPlayerOverHotbar(const std::vector<Figure>& figures,
                          const protocol::World& world, const Box& hotbar,
                          float dash) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end() || you->level == 0 || hotbar.max.x <= hotbar.min.x) {
    return false;
  }
  const float padding = Ui(kHotbarPadding);
  const float left = hotbar.min.x + padding;
  const float right = hotbar.max.x - padding;
  const float top = HealthTop(hotbar);
  const Box health{{left, top}, {right, top + Ui(48.0f)}};
  const ImVec2 number{left, health.max.y - Ui(19.0f)};
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float thin = std::max(1.0f, std::round(Ui(2.0f)));
  const Box experience{{0.0f, screen.y - thin}, {screen.x, screen.y}};
  BeginFrame("Your health", {number.x, health.min.y},
             {health.max.x, health.max.y + Ui(4.0f)});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  looks::HealthFace face = HealthOf(*you, world);
  face.dash = dash;
  looks::DrawHealth(draw, health, experience, number, face);
  draw->PopClipRect();
  const bool hovered = ImGui::IsWindowHovered();
  if (hovered) {
    Tooltip(About(*you));
  }
  const bool clicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
  ImGui::End();
  BeginFrame("You", {0.0f, screen.y - Ui(6.0f)}, screen);
  ImGui::SetCursorScreenPos({0.0f, screen.y - Ui(6.0f)});
  ImGui::InvisibleButton("##experience", {screen.x, Ui(6.0f)});
  ExperienceTip(world);
  ImGui::End();
  return clicked;
}

bool DrawTargetFrame(const std::vector<Figure>& figures, uint32_t target,
                     uint32_t target_player, const Box& place,
                     const MonsterTable& monsters,
                     const std::map<uint32_t, Telegraph>& telegraphs,
                     const std::map<uint32_t, factions::Faction>* factions,
                     const Figure* boss, const Box& under) {
  const auto picked = std::ranges::find_if(figures, [&](const Figure& f) {
    return Picked(f, target, target_player);
  });
  if (picked == figures.end() || picked->name.empty()) {
    return false;
  }
  looks::TargetFace face{.name = picked->name,
                         .level = static_cast<int>(picked->level),
                         .health = static_cast<int>(picked->health),
                         .most = static_cast<int>(picked->max_health),
                         .phase = static_cast<int>(picked->phase)};

  if (factions != nullptr && !picked->monster) {
    const auto side = factions->find(picked->faction);
    face.name = side != factions->end() ? NameOf(side->second) : "";
    face.faction = side != factions->end() ? &side->second : nullptr;
  }
  if (picked->monster && picked->phase != 0) {
    face.phases = PhasesOf(monsters, picked->kind);
  }
  if (const auto cast = telegraphs.find(picked->id);
      picked->monster && cast != telegraphs.end()) {
    face.cast = NameOf(picked->kind, cast->second.skill);
    face.wound = cast->second.Filled();
  }
  const ImVec2 min{place.min.x, place.min.y};
  const ImVec2 max{place.max.x, place.max.y};
  BeginFrame("Target", min, max);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  if (boss != nullptr) {
    looks::DrawTargetOverBoss(draw, place, under, face,
                              FaceOf(*boss, monsters));
  } else {
    looks::DrawTarget(draw, min, max, face);
  }
  draw->PopClipRect();
  ImGui::SetCursorScreenPos(min);
  const bool clicked =
      ImGui::InvisibleButton("##frame", {max.x - min.x, max.y - min.y});
  ImGui::End();
  return clicked;
}

}  // namespace nanommo
