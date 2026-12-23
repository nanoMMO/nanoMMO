#ifndef NANOMMO_CLIENT_SOUND_SOUNDSCAPE_H_
#define NANOMMO_CLIENT_SOUND_SOUNDSCAPE_H_

#include <array>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"

namespace nanommo {

/// Pan in [-1, 1], left to right.
struct Heard {
  float volume = 1.0f;
  float pan = 0.0f;
  /// Meters.
  float away = 0.0f;
};

/// In meters. It's at full volume up to kNear and silent past kFar.
constexpr float kNear = 4.0f;
constexpr float kFar = 40.0f;

/// right is the camera's right.
Heard Hear(Vector3 source, Vector3 ears, Vector3 right);

/// The times its clip has looped, and how far into a loop each foot comes down.
struct Gait {
  float loops = 0.0f;
  std::array<float, 2> footfalls{0.0f, 0.5f};
};

/// Where each foot's bone drops to near its lowest, from 0 to 1.
std::array<float, 2> Footfalls(const ModelAnimation& clip, int left, int right);

/// Which figures put a foot down since the last update.
class Footsteps {
 public:
  /// By Who. A figure that's left out has stopped, and starts afresh.
  std::vector<uint64_t> Update(const std::map<uint64_t, Gait>& gaits);

 private:
  std::map<uint64_t, float> loops_;
};

/// The skills players started since the last update, and the monsters' swings.
class Casts {
 public:
  void Swings(uint32_t kind, uint32_t skill, uint32_t swing_ms) {
    swings_[kind] = {skill, swing_ms};
  }

  std::vector<Figure> Update(const std::vector<Figure>& figures);

 private:
  std::map<uint32_t, std::pair<uint32_t, float>> skills_;
  /// By kind, the swing skill and its length in milliseconds.
  std::map<uint32_t, std::pair<uint32_t, uint32_t>> swings_;
  std::map<uint32_t, uint32_t> swung_;
};

/// A gate's sounds, as the loading screen's cover goes up and lifts.
class Passage {
 public:
  enum class Cue { kNothing, kDeparture, kArrival };

  Cue Update(bool covering, bool in_world);

 private:
  bool covering_ = false;
  bool in_world_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_SOUNDSCAPE_H_
