#include "client/ui/threshold.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>

#include <imgui.h>

#include "client/i18n/names.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo {

std::optional<uint32_t> Threshold::Update(float seconds, int land, Place at,
                                          bool dead) {
  if (dead || land != land_) {
    *this = {};
    land_ = land;
  }
  if (dead) {
    return std::nullopt;
  }
  const Gate* gate = GateInReach(land, at.x, at.z);
  offer_ = gate != nullptr ? std::optional<int>(gate->to) : std::nullopt;
  if (!taken_) {
    if (wanted_ && wanted_ == offer_) {
      Ask(*gate);
    }
    return std::nullopt;
  }
  const bool waited = *taken_ >= kTaking;
  *taken_ += seconds;
  if (*taken_ >= kTaking + kPatience) {
    taken_.reset();
  }
  return !waited && (!taken_ || *taken_ >= kTaking)
             ? std::optional<uint32_t>(static_cast<uint32_t>(to_))
             : std::nullopt;
}

void Threshold::Ask(const Gate& gate) {
  if (taken_) {
    return;
  }
  if (offer_ != gate.to) {
    wanted_ = gate.to;
    return;
  }
  wanted_.reset();
  to_ = gate.to;
  taken_ = 0.0f;
}

bool DrawPrompt(const Land& to, Vector3 over, const Camera3D& camera,
                bool touch) {
  constexpr const char* kKey = "F";
  const Fonts& fonts = GetFonts();
  const std::string name = LandTitle(to);
  const float size = Ui(26.0f);
  const float mark = Ui(30.0f);
  const float gap = Ui(9.0f);
  const ImVec2 room{Ui(14.0f), Ui(8.0f)};
  const ImVec2 words = looks::Extent(fonts.title, size, name);
  const ImVec2 cap = looks::Extent(fonts.bold, Ui(15.0f), kKey);
  const float first = touch ? mark : cap.x + Ui(9.0f);
  const ImVec2 box{room.x * 2.0f + first + gap + words.x,
                   room.y * 2.0f + std::max(words.y, mark)};
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const Vector2 at = GetWorldToScreen(over, camera);
  const float edge = Ui(16.0f);
  const ImVec2 min{
      std::clamp(at.x - box.x / 2.0f, edge,
                 std::max(edge, screen.x - box.x - edge)),
      std::clamp(at.y - box.y, edge, std::max(edge, screen.y - box.y - edge))};
  const ImVec2 max{min.x + box.x, min.y + box.y};
  ImGui::SetNextWindowPos(min);
  ImGui::SetNextWindowSize(box);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("Gate", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoSavedSettings);
  const bool clicked = ImGui::InvisibleButton("##through", box);
  const bool hovered = ImGui::IsItemHovered();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->PushClipRectFullScreen();
  looks::Dusk({min.x - Ui(40.0f), min.y - Ui(22.0f)},
              {max.x + Ui(40.0f), max.y + Ui(22.0f)}, {0.5f, 0.5f}, 0.55f);
  const float middle = (min.y + max.y) / 2.0f;
  if (touch) {
    looks::CutOver(draw, "gate", {min.x + room.x + mark / 2.0f, middle}, mark,
                   looks::kChalk, looks::kAsh);
  } else {
    looks::DrawKeyCap(draw, {min.x + room.x, middle - cap.y / 2.0f}, kKey, 641);
  }
  looks::WriteOver(draw, fonts.title, size,
                   {min.x + room.x + first + gap, middle - words.y / 2.0f},
                   hovered ? looks::kVermilion : looks::kChalk, name);
  draw->PopClipRect();
  ImGui::End();
  ImGui::PopStyleVar();
  return clicked;
}

}  // namespace nanommo
