#ifndef NANOMMO_CLIENT_SOUND_QUAKE_H_
#define NANOMMO_CLIENT_SOUND_QUAKE_H_

#include "client/sound/synth.h"

namespace nanommo {

/// A blow that breaks the ground, about a second long. Noise in nine bands,
/// repeated twice within 0.16 s, with a crack ahead of it and debris after.
Samples Quake(Noise& noise);

/// Falling dirt and stones over about `seconds`, as grains too short to have a
/// pitch.
Samples Debris(Noise& noise, float seconds, int count);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_QUAKE_H_
