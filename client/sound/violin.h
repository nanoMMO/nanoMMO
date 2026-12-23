#ifndef NANOMMO_CLIENT_SOUND_VIOLIN_H_
#define NANOMMO_CLIENT_SOUND_VIOLIN_H_

#include <atomic>
#include <span>

#include "client/sound/synth.h"
#include "client/sound/tune.h"

namespace nanommo {

/// Loop of a clockwork violinist in a stone square, as long as the tune, by
/// physical modeling. The same tune gives the same samples. Takes about 12 ms
/// for a second of the tune on one core of an M4 Pro. Returns early without
/// samples once `stop` is true.
///
/// ```
///  tune --> hands --> 4 strings --> bridge force --> body --+--> echo --> loop
///                        ^               |                  |
///                        +--- bridge <---+       ratchet ---+
/// ```
Samples ViolinSound(std::span<const Note> tune, const std::atomic<bool>& stop);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_VIOLIN_H_
