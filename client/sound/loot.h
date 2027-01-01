#ifndef NANOMMO_CLIENT_SOUND_LOOT_H_
#define NANOMMO_CLIENT_SOUND_LOOT_H_

#include <cstdint>

#include "client/sound/synth.h"

namespace nanommo {

/// Loot that lands in a leather pouch. Each seed gives another take.
Samples PickUp(uint32_t seed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_LOOT_H_
