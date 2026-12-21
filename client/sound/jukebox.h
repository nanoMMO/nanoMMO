#ifndef NANOMMO_CLIENT_SOUND_JUKEBOX_H_
#define NANOMMO_CLIENT_SOUND_JUKEBOX_H_

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace nanommo {

/// When the music plays and how loud, kept apart from raylib for tests without
/// a sound card. It fades in as the player enters, plays a song through, rests
/// in silence and plays the next, then fades out as they leave.
class Jukebox {
 public:
  /// In seconds.
  static constexpr float kFadeIn = 3.0f;
  static constexpr float kFadeOut = 1.5f;
  static constexpr float kRest = 45.0f;

  /// What the music should do this frame.
  enum class Cue { kNothing, kStart, kStop };

  /// Moves on by the frame's time, from whether the player is in the world,
  /// and whether a song is playing.
  Cue Update(float seconds, bool in_world, bool playing);

  /// From nothing to the song's full volume.
  float volume() const { return volume_; }

 private:
  float volume_ = 0.0f;
  float rest_ = 0.0f;
  bool started_ = false;
};

/// The order the songs play in, which is shuffled, each song once a round, and
/// the last of a round isn't the first of the next.
class Playlist {
 public:
  Playlist(size_t songs, uint32_t seed) : songs_(songs), random_(seed) {}

  /// Which song is next, from 0. There has to be one.
  size_t Next();

 private:
  size_t songs_;
  std::mt19937 random_;
  /// What's left of the round, the next at the back.
  std::vector<size_t> round_;
  bool played_ = false;
  size_t last_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_JUKEBOX_H_
