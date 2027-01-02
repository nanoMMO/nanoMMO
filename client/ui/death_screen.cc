#include "client/ui/death_screen.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

#include <imgui.h>
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/key_prompt.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kLongestFrame = 1.0f / 30.0f;

constexpr float kButtonWidth = 260.0f;

// Center of the title as a fraction of the screen height. The words are over
// the body, which fades in the middle.
constexpr float kWordsAt = 0.24f;

constexpr float kCauseUnder = 92.0f;
constexpr float kCauseSize = 40.0f;
constexpr float kButtonUnder = 164.0f;
constexpr float kTipUnder = 250.0f;

// Seconds in which the cause shows.
constexpr float kTelling = 0.8f;

// Seconds in which the numbers of the last hits fade.
constexpr float kClearing = 0.5f;

// Seconds in which the button and the tip show, once the body is gone.
constexpr float kOffering = 0.5f;

// Widest cause, as a share of the screen.
constexpr float kWidest = 0.9f;

void DrawCause(const std::string& cause, float shown) {
  if (cause.empty() || shown <= 0.0f) {
    return;
  }
  ImFont* font = GetFonts().bold;
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  float size = Ui(kCauseSize);
  const float wide = looks::Extent(font, size, cause).x;
  size *= std::min(kWidest * screen.x / wide, 1.0f);
  const float left = (screen.x - looks::Extent(font, size, cause).x) / 2.0f;
  looks::WriteCut(ImGui::GetForegroundDrawList(), font, size,
                  {left, screen.y * kWordsAt + Ui(kCauseUnder)},
                  Faded(looks::kBone, shown), Faded(looks::kInk, shown),
                  Ui(4.0f), cause);
}

}  // namespace

void DeathScreen::Tell(std::string cause) {
  cause_ = std::move(cause);
  told_ = 0.0f;
}

void DeathScreen::Update(float seconds, bool dead, bool potion) {
  const float time = std::min(seconds, kLongestFrame);
  clock_ += seconds;
  if (dead && !was_dead_) {
    words_.Proclaim(Tr("carpe diem"), clock_);
  }
  words_.Hold(dead, clock_);
  tips_.Follow(dead, TouchScreen(), potion ? &PotionTip() : nullptr);
  numbers_ = dead ? std::max(numbers_ - time / kClearing, 0.0f) : 1.0f;
  if (dead) {
    dark_ = std::min(dark_ + time * kDim / kDarken, kDim);
    if (dark_ >= kDim) {
      offered_ = std::min(offered_ + time / kOffering, 1.0f);
    }
    told_ = cause_.empty() ? 0.0f : std::min(told_ + time / kTelling, 1.0f);
  } else if (was_dead_) {
    dark_ = 1.0f;
    cause_.clear();
    offered_ = 0.0f;
  } else {
    dark_ = std::max(dark_ - time / kReturn, 0.0f);
  }
  was_dead_ = dead;
}

bool DeathScreen::Build(bool dead, uint32_t wait_ms, bool down) const {
  if (dark_ > 0.0f) {
    ImGui::GetBackgroundDrawList()->AddRectFilled(
        {0.0f, 0.0f}, ImGui::GetIO().DisplaySize,
        IM_COL32(0, 0, 0, static_cast<int>(dark_ * 255.0f)));
  }
  words_.Draw(clock_, kWordsAt);
  if (!dead) {
    return false;
  }
  DrawCause(cause_, told_);
  if (offered_ <= 0.0f) {
    return false;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImDrawList* draw = ImGui::GetBackgroundDrawList();

  DrawTip(draw, GetFonts().bold, GetFonts().text, tips_.Words(),
          screen.y * kWordsAt + Ui(kTipUnder), false, offered_);
  ImGui::SetNextWindowPos(
      {screen.x / 2.0f, screen.y * kWordsAt + Ui(kButtonUnder)},
      ImGuiCond_Always, {0.5f, 0.0f});
  ImGui::PushStyleVar(ImGuiStyleVar_Alpha, offered_);
  ImGui::Begin("Dead", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings);
  bool asked = false;
  if (wait_ms == 0) {
    asked = KeyedButton(N_("Respawn"), TouchScreen(), Ui(kButtonWidth)) || down;
  } else {
    // GameButton passes a label without a translation through.
    GameButton(
        absl::Substitute(Tr("Respawn in $0"), (wait_ms + 999) / 1000).c_str(),
        Ui(kButtonWidth), true, false);
  }
  ImGui::End();
  ImGui::PopStyleVar();
  return asked;
}

}  // namespace nanommo
