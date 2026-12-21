#ifndef NANOMMO_CLIENT_SOUND_JUKEBOX_H_
#define NANOMMO_CLIENT_SOUND_JUKEBOX_H_

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace nanommo {

/// When the music plays and how loud, apart from raylib for tests.
class Jukebox {
 public:
  /// In seconds.
  static constexpr float kFadeIn = 3.0f;
  static constexpr float kFadeOut = 1.5f;
  static constexpr float kRest = 45.0f;

  enum class Cue { kNothing, kStart, kStop };

  Cue Update(float seconds, bool in_world, bool playing);

  /// From 0 to 1.
  float volume() const { return volume_; }

 private:
  float volume_ = 0.0f;
  float rest_ = 0.0f;
  bool started_ = false;
};

/// Shuffled, with each song once a round.
class Playlist {
 public:
  Playlist(size_t songs, uint32_t seed) : songs_(songs), random_(seed) {}

  /// From 0. There has to be a song.
  size_t Next();

 private:
  size_t songs_;
  std::mt19937 random_;
  std::vector<size_t> round_;
  bool played_ = false;
  size_t last_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_JUKEBOX_H_
