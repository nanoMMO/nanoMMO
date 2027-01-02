#include "client/ui/meeting.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <raymath.h>
#include "absl/strings/str_cat.h"

#include "client/i18n/translations.h"
#include "client/platform/key_table.h"
#include "client/ui/key_names.h"
#include "client/ui/looks/fight.h"
#include "client/ui/theme.h"
#include "client/ui/told.h"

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
    float you = display.x / 2.0f;
    float them = you;
    for (const Figure& figure : company.figures) {
      if (figure.you || (figure.npc && figure.id == npc)) {
        (figure.you ? you : them) =
            Across(company.camera, figure.position, display)
                .value_or(display.x / 2.0f);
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
  const bool clicked = GameButton(label, 0.0f, true);
  if (!company.touch) {
    const std::string key = KeyName(Action::kUse);
    const ImVec2 corner = ImGui::GetItemRectMin();
    looks::DrawKeyCap(ImGui::GetWindowDrawList(),
                      {corner.x - Ui(4.0f), corner.y - Ui(6.0f)}, key, 533);
    TellHint(absl::StrCat(key, ", ", Tr(label)));
  }
  return clicked || company.answers;
}

}  // namespace nanommo
