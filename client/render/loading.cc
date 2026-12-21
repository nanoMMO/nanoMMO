#include "client/render/loading.h"

#include <algorithm>

#include <imgui.h>

#include "client/ui/logo.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "client/ui/tips.h"

namespace nanommo {

namespace {

// A frame that took long, such as the one that built the land, counts as a
// short one, so that the fog doesn't jump.
constexpr float kLongestFrame = 1.0f / 30.0f;

// How wide the logo's letters are, as a share of the screen's width, and how
// far down it their middle is, as a share of its height.
constexpr float kLogoWide = 0.46f;
constexpr float kLogoAt = 0.47f;

// In points, how far the tip ends above the bottom of the screen.
constexpr float kTipAbove = 48.0f;

// Fast at first, then slower as it ends.
float EaseOut(float share) {
  const float left = 1.0f - std::clamp(share, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

}  // namespace

void Loading::Cover() {
  if (stage_ == Stage::kNone) {
    shown_ = 0.0f;
  }
  lift_asked_ = false;
  if (stage_ != Stage::kCovered) {
    stage_ = Stage::kCovering;
  }
  time_ = 0.0f;
}

void Loading::Lift() {
  if (stage_ == Stage::kCovering || stage_ == Stage::kCovered) {
    lift_asked_ = true;
  }
  if (shown_ >= kShortest || stage_ == Stage::kNone) {
    stage_ = Stage::kLifting;
    time_ = 0.0f;
    lift_asked_ = false;
  }
}

void Loading::Update(float seconds) {
  if (stage_ != Stage::kNone) {
    shown_ += std::min(seconds, kLongestFrame);
  }
  switch (stage_) {
    case Stage::kCovering:
      stage_ = Stage::kCovered;
      break;
    case Stage::kCovered:
      if (lift_asked_ && shown_ >= kShortest) {
        Lift();
      }
      break;
    case Stage::kLifting:
      time_ += std::min(seconds, kLongestFrame);
      if (time_ >= kLift) {
        stage_ = Stage::kNone;
      }
      break;
    case Stage::kNone:
      break;
  }
}

float Loading::cover() const {
  switch (stage_) {
    case Stage::kCovering:
    case Stage::kCovered:
      return 1.0f;
    case Stage::kLifting:
      return 1.0f - std::clamp(time_ / kFade, 0.0f, 1.0f);
    case Stage::kNone:
      break;
  }
  return 0.0f;
}

float Loading::clear() const {
  switch (stage_) {
    case Stage::kCovering:
    case Stage::kCovered:
      return 0.0f;
    case Stage::kLifting:
      return EaseOut(time_ / kLift);
    case Stage::kNone:
      break;
  }
  return 1.0f;
}

void DrawLoadingScreen(float cover, const char* tip) {
  if (cover <= 0.0f) {
    return;
  }
  const float alpha = std::min(cover, 1.0f);
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  draw->AddRectFilled({0.0f, 0.0f}, screen, Faded(colors::kNight, alpha));
  DrawLogo(draw, {screen.x / 2.0f, screen.y * kLogoAt}, screen.x * kLogoWide,
           alpha);
  DrawTip(draw, tip, screen.y - ScreenSafeArea().bottom - Ui(kTipAbove), true,
          alpha);
}

}  // namespace nanommo
