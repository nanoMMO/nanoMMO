#ifndef NANOMMO_CLIENT_SOUND_SYNTH_H_
#define NANOMMO_CLIENT_SOUND_SYNTH_H_

#include <cstdint>
#include <vector>

namespace nanommo {

/// In samples a second.
constexpr int kRate = 44100;

/// One channel at kRate, from -1 to 1.
using Samples = std::vector<float>;

struct Stereo {
  Samples left;
  Samples right;
};

/// The same seed gives the same numbers, and the same sound.
class Noise {
 public:
  explicit Noise(uint32_t seed);

  /// From 0 to 1.
  float Uniform();

  float Between(float low, float high);

  /// White noise, from -1 to 1.
  float Next() { return Between(-1.0f, 1.0f); }

 private:
  uint32_t state_;
};

/// Gives what's below, around and above a frequency, which can change.
class Filter {
 public:
  struct Out {
    float low;
    float band;
    float high;
  };

  /// The higher the q, the narrower the band, and the longer it rings.
  Out Run(float in, float hertz, float q = 0.7f);

 private:
  float sum1_ = 0.0f;
  float sum2_ = 0.0f;
  float hertz_ = 0.0f;
  float g_ = 0.0f;
};

/// A sine whose frequency can glide without a click, as it keeps its phase.
class Oscillator {
 public:
  float Next(float hertz);

 private:
  /// In turns.
  float phase_ = 0.0f;
};

/// Up from 0 to 1 over attack, then down about two thirds each decay.
float Envelope(float t, float attack, float decay);

int SamplesIn(float seconds);

/// at is in seconds. The mix gets longer when it has to.
void Mix(Samples& mix, const Samples& sound, float at, float gain = 1.0f);

float Peak(const Samples& samples);

void Normalize(Samples& samples, float peak);

/// Of the loudest 0.4 seconds, in LUFS as both speakers play it, where one more
/// is a decibel louder to the ear.
float Loudness(const Samples& samples);

/// A sound cut off mid-wave clicks.
void FadeOut(Samples& samples);

/// Rounds off the loudest parts, as past 1 the speaker crackles.
void Limit(Samples& samples);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_SYNTH_H_
