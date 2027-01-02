#include "client/sound/jukebox.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>  // NOLINT(build/c++17)
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace nanommo {

Jukebox::Cue Jukebox::Update(float seconds, const Now& now) {
  leaving_ = std::max(leaving_ - seconds / kCrossfade, 0.0f);
  if (now.coming) {
    return Cue::kNothing;
  }
  if (!now.in_world) {
    // A player who comes back hears a song from the start, straight away.
    started_ = false;
    rest_ = 0.0f;
    elsewhere_ = 0.0f;
    if (!now.playing) {
      return Cue::kNothing;
    }
    volume_ = std::max(volume_ - seconds / kFadeOut, 0.0f);
    return volume_ == 0.0f ? Cue::kStop : Cue::kNothing;
  }
  if (now.playing) {
    volume_ = std::min(volume_ + seconds / kFadeIn, 1.0f);
    elsewhere_ = now.fits ? 0.0f : elsewhere_ + seconds;
    if (elsewhere_ < kSettle) {
      return Cue::kNothing;
    }
    elsewhere_ = 0.0f;
    leaving_ = volume_;
    volume_ = 0.0f;
    return Cue::kChange;
  }
  elsewhere_ = 0.0f;
  if (started_) {
    started_ = false;
    rest_ = kRest;
  }
  rest_ -= seconds;
  if (rest_ > 0.0f) {
    return Cue::kNothing;
  }
  started_ = true;
  volume_ = 0.0f;
  return Cue::kStart;
}

size_t Playlist::Next() {
  if (round_.empty()) {
    round_.resize(songs_);
    std::iota(round_.begin(), round_.end(), size_t{0});
    std::shuffle(round_.begin(), round_.end(), random_);
    if (played_ && songs_ > 1 && round_.back() == last_) {
      std::swap(round_.front(), round_.back());
    }
  }
  played_ = true;
  last_ = round_.back();
  round_.pop_back();
  return last_;
}

Programs::Programs(std::span<const std::string> files,
                   const world::World& world, uint32_t seed) {
  const auto add = [&](const Key& key, const auto& names) {
    std::vector<size_t> songs;
    for (size_t i = 0; i < files.size(); ++i) {
      if (std::ranges::contains(
              names, std::filesystem::path(files[i]).stem().string())) {
        songs.push_back(i);
      }
    }
    if (songs.empty()) {
      songs.resize(files.size());
      std::iota(songs.begin(), songs.end(), size_t{0});
    }
    Playlist playlist(songs.size(), seed + static_cast<uint32_t>(key.first));
    programs_.emplace(key, Program{std::move(songs), std::move(playlist)});
  };
  add(kWar, world.war_songs());
  for (int land = 0; land < world.lands_size(); ++land) {
    add({land, false}, world.lands(land).songs());
    if (!world.lands(land).lobby_songs().empty()) {
      add({land, true}, world.lands(land).lobby_songs());
    }
    open_.push_back(!world.lands(land).dungeon() &&
                    !world.lands(land).battle());
  }
}

Programs::Key Programs::KeyOf(const Place& place) const {
  if (place.war && open_[static_cast<size_t>(place.land)]) {
    return kWar;
  }
  const Key lobby{place.land, true};
  return place.lobby && programs_.contains(lobby) ? lobby
                                                  : Key{place.land, false};
}

std::optional<size_t> Programs::Next(const Place& place) {
  Program& program = programs_.at(KeyOf(place));
  if (program.songs.empty()) {
    return std::nullopt;
  }
  return program.songs[program.playlist.Next()];
}

bool Programs::Has(const Place& place, size_t song) const {
  return std::ranges::contains(programs_.at(KeyOf(place)).songs, song);
}

}  // namespace nanommo
