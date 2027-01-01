#include "client/ui/loading.h"

#include <algorithm>
#include <string>

#include <imgui.h>

#include "client/ui/logo.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "client/ui/tips.h"

namespace nanommo {

namespace {

// Seconds. Keeps a fade from jumping, since building a land is one long frame.
constexpr float kLongestFrame = 1.0f / 30.0f;

// Fractions of the screen's width and height.
constexpr float kLogoWide = 0.46f;
constexpr float kLogoAt = 0.47f;

// Points above the lower edge of the screen.
constexpr float kTipAbove = 48.0f;

float EaseOut(float share) {
  const float left = 1.0f - std::clamp(share, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

}  // namespace

void Loading::Cover() {
  lift_asked_ = false;
  if (covering()) {
    return;
  }
  if (stage_ == Stage::kNone) {
    shown_ = 0.0f;
  }
  cover_from_ = cover();
  clear_from_ = clear();
  stage_ = Stage::kCovering;
  time_ = 0.0f;
}

void Loading::CoverAtOnce() {
  *this = Loading();
  cover_from_ = 1.0f;
  clear_from_ = 0.0f;
  stage_ = Stage::kCovering;
}

void Loading::Lift() {
  if (covering()) {
    lift_asked_ = true;
  }
  if (stage_ == Stage::kNone ||
      (stage_ == Stage::kCovered && shown_ >= kShortest)) {
    stage_ = Stage::kLifting;
    time_ = 0.0f;
    lift_asked_ = false;
  }
}

void Loading::Update(float seconds) {
  const float step = std::min(seconds, kLongestFrame);
  if (stage_ != Stage::kNone) {
    // The tip stays on screen for the whole of a long frame.
    shown_ += covered() ? seconds : step;
  }
  switch (stage_) {
    case Stage::kCovering:
      // Advances one frame later, so that an opaque frame is presented first.
      if (cover() >= 1.0f) {
        stage_ = Stage::kCovered;
      }
      time_ += step;
      break;
    case Stage::kCovered:
      if (lift_asked_ && shown_ >= kShortest) {
        Lift();
      }
      break;
    case Stage::kLifting:
      time_ += step;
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
      return std::min(cover_from_ + time_ / kFade, 1.0f);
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
      return clear_from_;
    case Stage::kCovered:
      return 0.0f;
    case Stage::kLifting:
      return EaseOut(time_ / kLift);
    case Stage::kNone:
      break;
  }
  return 1.0f;
}

void DrawLoadingScreen(float cover, const std::string& tip) {
  if (cover <= 0.0f) {
    return;
  }
  const float alpha = std::min(cover, 1.0f);
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  draw->AddRectFilled({0.0f, 0.0f}, screen, Faded(colors::kNight, alpha));
  DrawLogo(draw, {screen.x / 2.0f, screen.y * kLogoAt}, screen.x * kLogoWide,
           alpha);
  DrawTip(draw, GetFonts().bold, GetFonts().text, tip,
          screen.y - ScreenSafeArea().bottom - Ui(kTipAbove), true, alpha);
}

}  // namespace nanommo
