#ifndef NANOMMO_CLIENT_SOUND_BOWING_H_
#define NANOMMO_CLIENT_SOUND_BOWING_H_

#include <array>
#include <cstddef>
#include <span>
#include <vector>

#include "client/sound/synth.h"
#include "client/sound/tune.h"

namespace nanommo {

/// G, D, A and E, as MIDI note numbers.
constexpr std::array<int, 4> kOpenStrings = {55, 62, 69, 76};

/// Samples of kRate per frame of the hands, for 2756 frames a second.
constexpr int kHandSamples = 16;
constexpr double kHandRate = static_cast<double>(kRate) / kHandSamples;

/// One string under both hands.
struct Touch {
  float hertz = 0.0f;
  /// 0 for an open string, 1 under a finger.
  float stopped = 0.0f;
  /// Force of the bow, 0 off the string.
  float force = 0.0f;
};

/// Both hands at one frame.
struct Hands {
  std::array<Touch, kOpenStrings.size()> strings;
  /// Velocity of the bow, negative for an up-bow.
  float speed = 0.0f;
  /// Distance from the bow to the bridge, as a share of the string's length.
  float beta = 0.1f;
  /// Factor on the noise of the friction.
  float rough = 1.0f;
};

double Hertz(double midi);

/// The hands over [from, to) seconds of a tune that repeats, where 0 is a start
/// of the tune. The range ends within the pass after that one and starts within
/// the pass before. `lean` has a factor on the bow's speed for each note.
std::vector<Hands> Perform(std::span<const Note> tune,
                           std::span<const double> lean, double from,
                           double to);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_BOWING_H_
