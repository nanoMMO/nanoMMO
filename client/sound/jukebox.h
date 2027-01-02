#ifndef NANOMMO_CLIENT_SOUND_JUKEBOX_H_
#define NANOMMO_CLIENT_SOUND_JUKEBOX_H_

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "common/content/world.pb.h"

namespace nanommo {

/// When the music plays and how loud, apart from raylib for tests.
class Jukebox {
 public:
  /// In seconds.
  static constexpr float kFadeIn = 3.0f;
  static constexpr float kFadeOut = 1.5f;
  static constexpr float kCrossfade = 5.0f;
  static constexpr float kRest = 6.0f;
  /// How long the player has to be in a place before the music starts, which
  /// keeps a walk along a border from changing it back and forth.
  static constexpr float kSettle = 4.0f;

  /// kChange starts a song while the one before fades out.
  enum class Cue { kNothing, kStart, kChange, kStop };

  struct Now {
    bool in_world = false;
    /// The next song is being fetched.
    bool coming = false;
    bool playing = false;
    /// The song that plays is one of the place.
    bool fits = true;
  };

  Cue Update(float seconds, const Now& now);

  /// From 0 to 1.
  float volume() const { return volume_; }
  /// Of the song before, after a kChange.
  float leaving() const { return leaving_; }

 private:
  float volume_ = 0.0f;
  float leaving_ = 0.0f;
  float rest_ = 0.0f;
  float elsewhere_ = 0.0f;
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

/// The songs of each land, of the lobbies and of guild wars. A song is an index
/// into the files.
class Programs {
 public:
  struct Place {
    int land = 0;
    /// The guild of the player is at war, whose songs play in the open lands.
    bool war = false;
    /// In the lobby of a battle.
    bool lobby = false;
  };

  /// A place whose songs aren't among the files has all of them.
  Programs(std::span<const std::string> files, const world::World& world,
           uint32_t seed);

  std::optional<size_t> Next(const Place& place);
  bool Has(const Place& place, size_t song) const;

 private:
  struct Program {
    std::vector<size_t> songs;
    Playlist playlist;
  };

  /// The land, and whether it's for the lobbies.
  using Key = std::pair<int, bool>;

  static constexpr Key kWar{-1, false};
  Key KeyOf(const Place& place) const;

  std::map<Key, Program> programs_;
  std::vector<bool> open_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_JUKEBOX_H_
