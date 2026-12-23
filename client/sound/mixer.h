#ifndef NANOMMO_CLIENT_SOUND_MIXER_H_
#define NANOMMO_CLIENT_SOUND_MIXER_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>  // NOLINT(build/c++11)
#include <optional>
#include <span>
#include <vector>

#include "client/sound/takes.h"

namespace nanommo {

/// Priority class of a sound, highest first. A new voice may steal one of the
/// same or a lower class.
enum class Role {
  kYourHit,
  /// Portal, chat mention and loot.
  kCall,
  /// Swing and spell layers of the local player.
  kYourSkill,
  kHit,
  kSkill,
  kYourStep,
  kStep,
};

constexpr std::size_t kRoles = 7;

/// Playback request.
struct Shot {
  Take take;
  Role role = Role::kStep;
  /// Delay in seconds. A negative value skips into the take.
  float in = 0.0f;
  float volume = 1.0f;
  /// [-1, 1], left to right.
  float pan = 0.0f;
  /// Playback rate. 2 is an octave up.
  float pitch = 1.0f;
  /// Distance in meters. Sets the low-pass of the air and the send to the
  /// echoes.
  float away = 0.0f;
  /// Skips the low-pass and the echoes.
  bool dry = false;
  /// 0 for none. Shots with the same role and group within kTogether are
  /// merged.
  uint64_t group = 0;
};

/// Acoustics around the listener.
enum class Space { kOpen, kHall };

/// Early reflections from a tapped delay line, plus a feedback delay network
/// for kHall.
class Echoes {
 public:
  Echoes();

  void set_space(Space space) { space_ = space; }

  void Add(std::span<const float> sent, std::span<float> left,
           std::span<float> right);

 private:
  Space space_ = Space::kOpen;
  std::vector<float> past_;
  std::size_t at_ = 0;
  std::array<std::vector<float>, 4> lines_;
  std::array<std::size_t, 4> line_at_{};
  std::array<float, 4> damped_{};
  float dull_left_ = 0.0f;
  float dull_right_ = 0.0f;
};

/// Software mixer with a fixed voice pool. Play() and Fill() may run on
/// different threads.
///
///   Play() --Shot--> asked_ --Start()--> voices --+--dry----------+--> limiter
///                                       (x dip)   +--send--Echoes-+
class Mixer {
 public:
  static constexpr std::size_t kVoices = 28;
  /// Seconds.
  static constexpr float kTogether = 0.035f;
  /// Gain of the ducked roles during a hit by the local player.
  static constexpr float kDucked = 0.5f;
  /// Output ceiling of the look-ahead limiter.
  static constexpr float kCeiling = 0.89f;

  Mixer();

  /// Voice cap per role.
  static std::size_t MostOf(Role role);

  void Play(const Shot& shot);

  void set_space(Space space);

  /// Overwrites both channels with the next samples.
  void Fill(std::span<float> left, std::span<float> right);

  /// Active and scheduled voices, without those that fade out.
  std::size_t Count() const;
  std::size_t Count(Role role) const;

 private:
  struct Voice {
    Shot shot;
    /// Samples until the start, negative once playing.
    int starts = 0;
    /// Read position in the take, in frames.
    double at = 0.0;
    float left = 0.0f;
    float right = 0.0f;
    float send = 0.0f;
    float dull = 0.0f;
    std::array<float, 2> past{};
    bool heard = false;
    /// Remaining fade-out samples, -1 if none.
    int fading = -1;
  };

  void Start(const Shot& shot);
  static void Stop(Voice& voice);
  /// Computes the ducking envelope for the current block.
  void Dip();
  void Run(Voice& voice, std::span<float> left, std::span<float> right);
  void Limit(std::span<float> left, std::span<float> right);
  std::size_t CountOf(std::optional<Role> role) const;
  /// Candidate for voice stealing, by role and then by remaining loudness.
  /// Limited to one role if given.
  Voice* Weakest(std::optional<Role> role);

  mutable std::mutex mutex_;
  std::vector<Shot> asked_;
  std::vector<Take> spent_;
  Space space_ = Space::kOpen;

  /// Below: state of Fill().
  mutable std::mutex filling_;
  std::vector<Voice> voices_;
  std::vector<float> sent_;
  std::vector<float> dip_;
  Echoes echoes_;
  float duck_ = 1.0f;
  int ducking_ = 0;
  /// Limiter delay line, interleaved.
  std::vector<float> ahead_;
  std::size_t ahead_at_ = 0;
  float gain_ = 1.0f;
  float held_ = 1.0f;
  int hold_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_MIXER_H_
