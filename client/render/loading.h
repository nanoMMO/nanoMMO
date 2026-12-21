#ifndef NANOMMO_CLIENT_RENDER_LOADING_H_
#define NANOMMO_CLIENT_RENDER_LOADING_H_

namespace nanommo {

/// When a screen covers the world, kept apart from raylib and ImGui for tests.
/// It covers entering a world or a land until the land is built, then fades as
/// the fog lifts nearest first, letting the land come out of its sky.
class Loading {
 public:
  /// In seconds.
  static constexpr float kFade = 0.4f;
  static constexpr float kLift = 1.5f;
  /// How long the cover stays up at least, however soon the land is built,
  /// which keeps it from flashing by and leaves time to look at its tip.
  static constexpr float kShortest = 2.1f;

  /// Covers the world from the next frame on.
  void Cover();

  /// Whether the last frame drawn was covered, so that a land built now,
  /// which holds up the next frame, is built behind the cover.
  bool covered() const { return stage_ == Stage::kCovered; }

  /// Whether the cover's up, or going up.
  bool covering() const {
    return stage_ == Stage::kCovering || stage_ == Stage::kCovered;
  }

  /// The land is built, so the cover fades and the fog lifts, once it's
  /// been up for kShortest.
  void Lift();

  /// Moves on by the frame's time, once the frame is drawn.
  void Update(float seconds);

  /// How much of the screen the cover hides, from 0 to 1.
  float cover() const;

  /// How far the fog has lifted, from 0, where it hides all but what's
  /// nearest, to 1, the land's own fog.
  float clear() const;

 private:
  enum class Stage { kNone, kCovering, kCovered, kLifting };

  Stage stage_ = Stage::kNone;
  float time_ = 0.0f;
  // In seconds, how long the cover has been up, from when it started to go up
  // after the world was clear.
  float shown_ = 0.0f;
  // Whether the land is built, and the cover waits until it's been up for
  // kShortest.
  bool lift_asked_ = false;
};

/// Draws the cover over everything else, as much of it as cover says, the
/// dark with the game's logo in the middle of it and a tip at the bottom, in
/// English, or null for none.
void DrawLoadingScreen(float cover, const char* tip);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LOADING_H_
