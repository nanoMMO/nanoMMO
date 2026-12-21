#include "client/sound/jukebox.h"

#include <algorithm>
#include <cstddef>
#include <numeric>
#include <utility>

namespace nanommo {

Jukebox::Cue Jukebox::Update(float seconds, bool in_world, bool playing) {
  if (!in_world) {
    // A player who comes back hears a song from its start, straight away.
    started_ = false;
    rest_ = 0.0f;
    if (!playing) {
      return Cue::kNothing;
    }
    volume_ = std::max(volume_ - seconds / kFadeOut, 0.0f);
    return volume_ == 0.0f ? Cue::kStop : Cue::kNothing;
  }
  if (playing) {
    volume_ = std::min(volume_ + seconds / kFadeIn, 1.0f);
    return Cue::kNothing;
  }
  // The song has played through, so the music rests before the next.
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

}  // namespace nanommo
