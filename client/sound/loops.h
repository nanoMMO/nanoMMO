#ifndef NANOMMO_CLIENT_SOUND_LOOPS_H_
#define NANOMMO_CLIENT_SOUND_LOOPS_H_

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>  // NOLINT(build/c++11)
#include <map>
#include <span>
#include <string>

#include "client/sound/synth.h"
#include "client/sound/takes.h"

namespace nanommo {

/// A loop at a place, for one frame.
struct HeardLoop {
  /// "fountain", or a name given to Loops::Use().
  std::string name;
  /// Meters.
  float away = 0.0f;
  /// In [-1, 1], left to right.
  float pan = 0.0f;
  /// Position in the loop, which wraps around at the end.
  double seconds = 0.0;
};

/// 1 up to 5 m, 0.5 at 12 m and 0 from 30 m on.
float Carries(float away);

/// Loops that sound from places in the world, such as a fountain and a violin.
/// Each follows the position the source gives, which keeps it in step with what
/// is drawn there.
///
///   Make() --thread--> made_ --Hear()--> loops_ --Fill()--> channels
class Loops {
 public:
  /// Returns early once the argument is true.
  using Synth = std::function<Samples(const std::atomic<bool>& stop)>;

  /// Has the loop "fountain".
  explicit Loops(uint32_t seed);
  /// Stops the threads of Make() and waits for them.
  ~Loops();

  Loops(const Loops&) = delete;
  Loops& operator=(const Loops&) = delete;

  /// Mono, for the loop of that name. A name without samples is silent.
  void Use(const std::string& name, const Samples& samples);

  /// As Use(), with samples that `synth` makes on a separate thread, which
  /// Emscripten lacks. The loop is silent until a Hear() finds them ready.
  void Make(const std::string& name, Synth synth);

  /// Loops that aren't among these fade out.
  void Hear(std::span<const HeardLoop> heard);

  /// Volume of a loop by the last Hear(), from 0 to 1 as Carries() has it. 0
  /// for a loop that wasn't heard or has no samples yet.
  float VolumeOf(const std::string& name) const;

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

  void Use(const std::string& name, Take take);

  std::map<std::string, Take> loops_;
  std::map<std::string, Voice> voices_;
  std::atomic<bool> stop_ = false;
  /// Declared after stop_, since a future of std::async() joins the thread as
  /// it is destroyed.
  std::map<std::string, std::future<Take>> made_;
};

/// Loop of a fountain's water, 8 s long.
Samples FountainSound(uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_LOOPS_H_
