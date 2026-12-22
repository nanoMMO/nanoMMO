#ifndef NANOMMO_CLIENT_RENDER_LOADING_H_
#define NANOMMO_CLIENT_RENDER_LOADING_H_

namespace nanommo {

/// The cover over the world while a land is built, apart from raylib and ImGui.
class Loading {
 public:
  /// In seconds.
  static constexpr float kFade = 0.4f;
  static constexpr float kLift = 1.5f;
  /// In seconds, which leaves time for its tip.
  static constexpr float kShortest = 2.1f;

  /// Fades in over kFade. Asking again while it's up changes nothing.
  void Cover();

  /// A land built now is built behind the cover, as it holds up the frame.
  bool covered() const { return stage_ == Stage::kCovered; }

  bool covering() const {
    return stage_ == Stage::kCovering || stage_ == Stage::kCovered;
  }

  /// The cover fades once it's been up for kShortest.
  void Lift();

  void Update(float seconds);

  /// From 0 to 1.
  float cover() const;

  /// From 0, where the fog hides all but what's nearest, to 1.
  float clear() const;

 private:
  enum class Stage { kNone, kCovering, kCovered, kLifting };

  Stage stage_ = Stage::kNone;
  float time_ = 0.0f;
  float shown_ = 0.0f;
  // As the cover was asked for.
  float cover_from_ = 0.0f;
  float clear_from_ = 1.0f;
  bool lift_asked_ = false;
};

/// The tip is in English, or null for none.
void DrawLoadingScreen(float cover, const char* tip);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LOADING_H_
