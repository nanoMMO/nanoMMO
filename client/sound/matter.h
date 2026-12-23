#ifndef NANOMMO_CLIENT_SOUND_MATTER_H_
#define NANOMMO_CLIENT_SOUND_MATTER_H_

#include <cstddef>
#include <span>
#include <vector>

#include "client/sound/synth.h"

namespace nanommo {

/// Decibels to an amplitude.
float Level(float decibels);

/// Noise in one band, about an octave wide.
struct Band {
  float hertz;
  /// Decibels.
  float level;
  /// Time constant, seconds.
  float decay;
  /// Seconds.
  float attack = 0.0004f;
};

/// Subtractive noise with one envelope per band. Struck objects lose their high
/// bands first.
void AddBurst(Samples& mix, Noise& noise, float at, std::span<const Band> bands,
              float gain = 1.0f);

/// Stick-slip friction. The amplitude jumps `rate` times a second to a level in
/// [`least`, 1], smoothed over half a jump.
void Roughen(Samples& samples, Noise& noise, float rate, float least);

/// Granular synthesis, a cloud of short damped sines.
struct Grains {
  int count;
  /// Seconds. Onset times follow a gamma distribution of order 2 with this
  /// mean.
  float over;
  /// Hertz, log-uniform.
  float low;
  float high;
  /// Periods until a grain has decayed by 1/e.
  float periods;
  /// Amplitudes are u^skew, u uniform in [0, 1]. A higher skew gives fewer loud
  /// grains.
  float skew = 2.0f;
};
void AddGrains(Samples& mix, Noise& noise, float at, const Grains& grains,
               float gain);

/// One resonance of a struck object.
struct Mode {
  float hertz;
  /// Time constant, seconds.
  float decay;
  float gain;
};

/// Modal synthesis. A two-pole resonator per mode, driven by the contact force.
void AddModes(Samples& mix, float at, const Samples& force,
              std::span<const Mode> modes, float gain);

/// Contact force of `hits` raised-cosine pulses, `width` seconds each, over
/// `over` seconds with falling strength. The bandwidth is about 1 / width, as
/// in Hertzian contact.
Samples ContactPulses(Noise& noise, float width, int hits, float over);

/// Bending and torsion modes of a free bar such as a blade, up to `highest` Hz.
/// `damping` is in 1/s at 1 kHz and grows with frequency. Modes well below
/// `coincidence` Hz radiate little.
std::vector<Mode> BarModes(Noise& noise, float lowest, float highest,
                           float damping, float coincidence);

/// Modes of a thin plate with sides of `ratio`, up to `highest` Hz.
std::vector<Mode> PlateModes(Noise& noise, float lowest, float highest,
                             float ratio, float damping, float coincidence);

/// `count` modes log-spaced over [low, high] Hz. The time constant goes from
/// `decay_low` to `decay_high`.
std::vector<Mode> BodyModes(Noise& noise, int count, float low, float high,
                            float decay_low, float decay_high);

/// Sine glide from `from` to `to` Hz with time constant `glide`, for a soft
/// mass under a blow.
void AddThump(Samples& mix, float at, float from, float to, float glide,
              float decay, float gain);

/// tanh saturation with unit gain at low levels.
void Saturate(Samples& samples, float drive);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_MATTER_H_
