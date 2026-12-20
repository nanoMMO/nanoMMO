#include "client/render/loading.h"

#include <imgui.h>

#include <algorithm>

#include "client/i18n/translations.h"
#include "client/ui/proclamation.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// A frame that took long, such as the one that built the land, counts as a
// short one, so that the fog doesn't jump.
constexpr float kLongestFrame = 1.0f / 30.0f;

// How far down the screen the middle of the words is, as a share of its
// height, and in seconds, how long apart the gleam crosses them.
constexpr float kWordsAt = 0.45f;
constexpr double kGleamEvery = 2.5;

// Fast at first, then slower as it ends.
float EaseOut(float share) {
  const float left = 1.0f - std::clamp(share, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

}  // namespace

// The loading screen's words come in whole before the cover lifts.
static_assert(Proclamation::InFull(7) + 0.2 <= Loading::kInFull);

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
  if (shown_ >= kInFull || stage_ == Stage::kNone) {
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
      if (lift_asked_ && shown_ >= kInFull) {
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

void DrawLoadingScreen(float cover, float shown) {
  if (cover <= 0.0f) {
    return;
  }
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  // The login screen's embers, rising on from where they were there.
  DrawBackdrop(draw, screen, static_cast<float>(ImGui::GetTime()),
               std::min(cover, 1.0f));
  // The words stay a little longer than the backdrop behind them, and their
  // gleam comes round while the cover stays up.
  Proclamation::DrawAt("nanoMMO", Tr("Loading"), Proclamation::Tone::kPlace,
                       shown, std::clamp(cover * 1.5f, 0.0f, 1.0f), kWordsAt,
                       kGleamEvery);
}

}  // namespace nanommo
