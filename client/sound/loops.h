#ifndef NANOMMO_CLIENT_SOUND_LOOPS_H_
#define NANOMMO_CLIENT_SOUND_LOOPS_H_

#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "client/sound/synth.h"

namespace nanommo {

/// A loop at a place, for one frame.
struct HeardLoop {
  /// "fountain", or a name given to Loops::Use().
  std::string name;
  /// Meters.
  float away = 0.0f;
  /// In [-1, 1], left to right.
  float pan = 0.0f;
  /// Position in the loop, which wraps around at its end.
  double seconds = 0.0;
};

/// 1 up to 5 m, 0.5 at 12 m and 0 from 30 m on.
float Carries(float away);

/// Loops that sound from places in the world, such as a fountain and a violin.
/// Each follows the position its source gives, which keeps it in step with what
/// is drawn there.
class Loops {
 public:
  explicit Loops(uint32_t seed);

  /// Mono, for the loop of that name. A name without samples is silent, as
  /// "violin" is.
  void Use(const std::string& name, Samples samples);

  /// Loops that aren't among these fade out.
  void Hear(std::span<const HeardLoop> heard);

  /// Adds into the channels.
  void Fill(std::span<float> left, std::span<float> right);

 private:
  struct Voice {
    /// Sample in the loop.
    std::size_t at = 0;
    std::size_t wanted = 0;
    float volume = 0.0f;
    float pan = 0.0f;
    float left = 0.0f;
    float right = 0.0f;
    bool started = false;
    /// Fades out before it moves to the wanted position.
    bool moves = false;
  };

  std::map<std::string, Samples> samples_;
  std::map<std::string, Voice> voices_;
};

/// Loop of a fountain's water, 8 s long.
Samples FountainSound(uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_LOOPS_H_
