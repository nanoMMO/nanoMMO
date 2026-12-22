#ifndef NANOMMO_CLIENT_SOUND_LAYERS_H_
#define NANOMMO_CLIENT_SOUND_LAYERS_H_

#include <cstddef>
#include <span>

#include "client/sound/synth.h"

namespace nanommo {

/// Of a sample, from the start of its sound.
constexpr float Seconds(std::size_t i) { return static_cast<float>(i) / kRate; }

enum class Pass { kLow, kBand, kHigh };

/// Noise through a filter, at one loudness whatever the q.
Samples Hiss(Noise& noise, float seconds, float hertz, float q, Pass pass,
             float attack, float decay);

/// About per_second clicks at the envelope's top, each ringing around hertz.
Samples Crackle(Noise& noise, float seconds, float per_second, float hertz,
                float q, float attack, float decay);

Samples Click(Noise& noise, float hertz);

/// A sine that glides from one pitch to the other.
Samples Tone(float seconds, float from, float to, float attack, float decay);

/// Up from 0 to 1 at peak, a share of the way through, and back to 0 at 1.
float Swell(float t, float peak);

/// Noise in a band that moves from one frequency toward the other and back.
Samples Whoosh(Noise& noise, float seconds, float from, float to, float peak);

/// Duller too, as it comes back off walls.
void Echo(Samples& sound, float after, float gain);

/// A blade through the air, which rises to its peak, falls away faster, and
/// drops in pitch once it's past.
Samples Swish(Noise& noise, float seconds, float low, float high, float peak);

/// A note that dies away by two thirds each decay.
struct Note {
  float hertz;
  float decay;
  float gain;
  float attack = 0.0f;
};
void AddNote(Samples& mix, float at, const Note& note);
/// All at once, which is several times faster than one by one.
void AddNotes(Samples& mix, float at, std::span<const Note> notes);

/// The high shimmer of a blade drawn or swung, over about `seconds`.
Samples Shing(Noise& noise, float seconds, float pitch);

/// Struck steel, whose partials aren't whole multiples of the lowest, hertz.
Samples Clang(Noise& noise, float hertz, float ring);

/// The wet tear of a cut.
Samples Slice(Noise& noise, float seconds, float high, float low);

/// The weight under a blow, whose pitch falls from one to the other within
/// `glide` seconds. More drive is a rougher one, which small speakers carry.
Samples Thump(float from, float to, float glide, float decay, float drive);

/// Air drawn in ahead of a blow, loudest at its end.
Samples Intake(Noise& noise, float seconds, float pitch);

/// The reverb of a stone yard, which darkens over `seconds` as it dies away.
Stereo Room(const Samples& sent, float seconds);

/// Fades to silence within a few milliseconds before `at` seconds, for good.
void Hush(Samples& samples, float at);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_LAYERS_H_
