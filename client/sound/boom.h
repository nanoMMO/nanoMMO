#ifndef NANOMMO_CLIENT_SOUND_BOOM_H_
#define NANOMMO_CLIENT_SOUND_BOOM_H_

#include "client/sound/synth.h"

namespace nanommo {

struct Force {
  /// Factor on the decay times, 1 for a basic attack.
  float length = 1.0f;
  /// Level of the first 8 ms, about 0.6 on flesh and 1 on hard materials.
  float crack = 1.0f;
  /// Two more bursts within 150 ms, for a finishing blow.
  bool echoes = false;
};

/// Weight of a hit in noise bands, without a pitch. Sample 0 is the contact,
/// and the peak is about 1.
///
///   Hz    55-95  |=========-----      decay 55-75 ms
///   Hz  210-430  |==-                 decay 20 ms, longer sounds like a box
///   Hz  950-7800 |====--              decay 30-38 ms
///   crack        |=                   decay 4-7 ms
Samples Boom(Noise& noise, const Force& force);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_BOOM_H_
