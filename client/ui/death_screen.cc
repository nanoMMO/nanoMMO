#include "client/ui/death_screen.h"

#include <algorithm>
#include <cstdint>
#include <string>

#include <imgui.h>
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// A frame that took long counts as a short one, as for the loading screen.
constexpr float kLongestFrame = 1.0f / 30.0f;

// In points, how wide Respawn is.
constexpr float kButtonWidth = 260.0f;

// How far down the screen the middle of the words is, as a share of its
// height.
constexpr float kWordsAt = 0.4f;

// In points, how far under them Respawn is, and the tip.
constexpr float kButtonUnder = 110.0f;
constexpr float kTipUnder = 196.0f;

}  // namespace

void DeathScreen::Update(float seconds, bool dead) {
  const float time = std::min(seconds, kLongestFrame);
  clock_ += seconds;
  if (dead && !was_dead_) {
    words_.Proclaim(Tr("Carpe diem"), "", Proclamation::Tone::kDeath, clock_);
  }
  words_.Hold(dead, clock_);
  tips_.Follow(dead, TouchScreen());
  if (dead) {
    dark_ = std::min(dark_ + time * kDim / kDarken, kDim);
  } else if (was_dead_) {
    // Back in the middle: from all dark, so that the jump there is hidden.
    dark_ = 1.0f;
  } else {
    dark_ = std::max(dark_ - time / kReturn, 0.0f);
  }
  was_dead_ = dead;
}

bool DeathScreen::Build(bool dead, uint32_t wait_ms) const {
  if (dark_ > 0.0f) {
    ImGui::GetBackgroundDrawList()->AddRectFilled(
        {0.0f, 0.0f}, ImGui::GetIO().DisplaySize,
        IM_COL32(0, 0, 0, static_cast<int>(dark_ * 255.0f)));
  }
  // Fading as they come back.
  words_.Draw(clock_, kWordsAt);
  if (!dead) {
    return false;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  // A red that comes in from the edges.
  const float edge = std::min(screen.x, screen.y) * 0.3f;
  const ImU32 red = Faded(colors::kWine, 0.7f);
  const ImU32 clear = Faded(colors::kWine, 0.0f);
  draw->AddRectFilledMultiColor({0.0f, 0.0f}, {edge, screen.y}, red, clear,
                                clear, red);
  draw->AddRectFilledMultiColor({screen.x - edge, 0.0f}, screen, clear, red,
                                red, clear);
  // It comes in as the world darkens.
  DrawTip(draw, tips_.text(), screen.y * kWordsAt + Ui(kTipUnder), false,
          dark_ / kDim);
  // Respawn under the words and their rule.
  ImGui::SetNextWindowPos(
      {screen.x / 2.0f, screen.y * kWordsAt + Ui(kButtonUnder)},
      ImGuiCond_Always, {0.5f, 0.0f});
  ImGui::Begin("Dead", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings);
  // Whole seconds, rounded up, so that it says 1 until it's time.
  const uint32_t seconds = (wait_ms + 999) / 1000;
  const bool ready = wait_ms == 0;
  // GameButton translates Respawn, and what's already in the player's language
  // stays as it is.
  const std::string label =
      ready ? N_("Respawn") : absl::Substitute(Tr("Respawn in $0"), seconds);
  const bool clicked = GameButton(label.c_str(), Ui(kButtonWidth), true, ready);
  ImGui::End();
  return clicked && ready;
}

}  // namespace nanommo
