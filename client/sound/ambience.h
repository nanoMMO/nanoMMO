#ifndef NANOMMO_CLIENT_SOUND_AMBIENCE_H_
#define NANOMMO_CLIENT_SOUND_AMBIENCE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "client/sound/synth.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// How loud each sound should be, from 0 to 1.
struct Hearing {
  float rain = 0.0f;
  float downpour = 0.0f;
  /// On the sea, when we're by it.
  float water = 0.0f;
  float wind = 0.0f;
  float fire = 0.0f;
  float lava = 0.0f;
  float crickets = 0.0f;
  float birds = 0.0f;
  float owls = 0.0f;
  /// Off the Crypt's stone.
  float drips = 0.0f;
  /// Of a terminal in use.
  float hum = 0.0f;
};

/// With the weather off, the sound follows the time of day alone.
Hearing HearingOf(int land, const protocol::Sky& sky, bool by_water,
                  bool weather);

/// The weather and the time of day, as loops with birds, owls and thunder.
class Ambience {
 public:
  explicit Ambience(uint32_t seed);

  /// A recording in place of the sound made from numbers, as loud as it.
  void UseRain(Samples left, Samples right);

  void UseFire(Samples left, Samples right);

  /// Blows now and then, more often the windier it is.
  void UseGust(const Samples& left, const Samples& right);

  /// Adds into the channels, as each loop glides to the loudness in hearing.
  void Fill(std::span<float> left, std::span<float> right,
            const Hearing& hearing);

  /// The pan goes from -1, the left, to 1, the right.
  void Thunder(float metres, float pan);

 private:
  enum Bed {
    kRain,
    kDownpour,
    kWater,
    kWind,
    kFire,
    kLava,
    kCrickets,
    kHum,
    kBeds
  };

  struct Loop {
    Samples left;
    Samples right;
    float level = 0.0f;
  };

  struct Voice {
    Samples samples;
    std::size_t at = 0;
    std::size_t wait = 0;
    float gain = 1.0f;
    float pan = 0.0f;
  };

  void Call(const Samples& samples, float gain, float pan, float wait = 0.0f);

  /// False for an empty recording.
  bool Recorded(Bed bed, Samples& left, Samples& right) const;

  Noise noise_;
  std::array<Loop, kBeds> beds_;
  std::size_t played_ = 0;
  std::vector<Voice> voices_;
  float next_bird_ = 2.0f;
  float next_owl_ = 8.0f;
  float next_drip_ = 1.0f;
  float next_gust_ = 4.0f;
  Samples gust_;
  uint32_t takes_ = 0;
};

Samples ThunderSound(float metres, uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_AMBIENCE_H_
