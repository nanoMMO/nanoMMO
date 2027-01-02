#include "client/ui/meeting.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <raymath.h>

#include "client/ui/key_prompt.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Meters between two who talk.
constexpr float kLeave = 6.0f;
// Over the feet, where a figure is widest.
constexpr float kChest = 1.2f;

/// Pixels from the left edge of the screen, or nullopt for a place behind the
/// camera.
std::optional<float> Across(const Camera3D& camera, Vector3 feet,
                            ImVec2 display) {
  const Vector3 chest = Vector3Add(feet, {0.0f, kChest, 0.0f});
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  if (Vector3DotProduct(ahead, Vector3Subtract(chest, camera.position)) <=
      0.0f) {
    return std::nullopt;
  }
  return GetWorldToScreenEx(chest, camera, static_cast<int>(display.x),
                            static_cast<int>(display.y))
      .x;
}

}  // namespace

int YourLevel(const Company& company) {
  const auto you = std::ranges::find_if(company.figures, &Figure::you);
  return you != company.figures.end() ? static_cast<int>(you->level) : 1;
}

bool WalkedAway(const Company& company, uint32_t npc) {
  const std::vector<Figure>& figures = company.figures;
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const auto them = std::ranges::find_if(figures, [npc](const Figure& figure) {
    return figure.npc && figure.id == npc;
  });
  return you != figures.end() && them != figures.end() &&
         std::hypot(you->position.x - them->position.x,
                    you->position.z - them->position.z) > kLeave;
}

float BesideBoth(float screen, float free, float you, float them, float width) {
  // From the middle of a body.
  const float gap = Ui(80.0f);
  const float margin = Ui(12.0f);
  const float left = std::min(you, them) - gap;
  const float right = std::max(you, them) + gap;
  const bool fits_left = left - width >= margin;
  const float at =
      right + width <= free - margin || (!fits_left && screen - right > left)
          ? right
          : left - width;
  return std::max(margin, std::min(at, screen - margin - width));
}

void BeginMeeting(const Company& company, uint32_t npc, const std::string& name,
                  float width, bool* open) {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  const float wide = std::min(width, display.x);
  ImGui::SetNextWindowSize({wide, 0.0f});
  if (display.y > display.x) {
    ImGui::SetNextWindowPos({display.x / 2.0f, display.y * 0.85f},
                            ImGuiCond_Appearing, {0.5f, 1.0f});
  } else {
    // The camera follows the player, who can still be on the way to the NPC.
    const float you = display.x / 2.0f;
    float them = you;
    for (const Figure& figure : company.figures) {
      if (figure.npc && figure.id == npc) {
        them = Across(company.camera, figure.position, display).value_or(you);
      }
    }
    ImGui::SetNextWindowPos(
        {BesideBoth(display.x, company.tracker.value_or(display.x), you, them,
                    wide),
         display.y * 0.46f},
        ImGuiCond_Appearing, {0.0f, 0.5f});
  }
  BeginPanel(name.c_str(), open,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
}

bool AnswerButton(const Company& company, const char* label) {
  return KeyedButton(label, company.touch) || company.answers;
}

}  // namespace nanommo
