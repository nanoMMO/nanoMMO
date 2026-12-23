#ifndef NANOMMO_CLIENT_RENDER_LOADING_H_
#define NANOMMO_CLIENT_RENDER_LOADING_H_

namespace nanommo {

/// Fade state of the loading screen. Independent of raylib and ImGui.
class Loading {
 public:
  /// Seconds.
  static constexpr float kFade = 0.4f;
  static constexpr float kLift = 1.5f;
  /// Minimum time on screen in seconds, enough to read the tip.
  static constexpr float kShortest = 2.1f;

  /// Starts the fade in. No effect if covering or covered.
  void Cover();

  /// Fully opaque. Load the land now, since that blocks the frame.
  bool covered() const { return stage_ == Stage::kCovered; }

  bool covering() const {
    return stage_ == Stage::kCovering || stage_ == Stage::kCovered;
  }

  /// Fades out, at the earliest after kShortest.
  void Lift();

  void Update(float seconds);

  /// Opacity, [0, 1].
  float cover() const;

  /// Visibility range during the fade, from 0 for dense fog to 1.
  float clear() const;

 private:
  enum class Stage { kNone, kCovering, kCovered, kLifting };

  Stage stage_ = Stage::kNone;
  float time_ = 0.0f;
  float shown_ = 0.0f;
  // Values when Cover() was called.
  float cover_from_ = 0.0f;
  float clear_from_ = 1.0f;
  bool lift_asked_ = false;
};

/// `tip` is untranslated English, or nullptr.
void DrawLoadingScreen(float cover, const char* tip);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LOADING_H_
