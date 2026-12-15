#ifndef NANOMMO_SERVER_WORLD_TICK_H_
#define NANOMMO_SERVER_WORLD_TICK_H_

#include <chrono>

#include "absl/status/statusor.h"

namespace nanommo {

/// Returns the time between two simulation ticks, accurate to the nanosecond,
/// when the world is updated `ticks_per_second` times a second. Returns an
/// InvalidArgument error if `ticks_per_second` isn't positive.
absl::StatusOr<std::chrono::nanoseconds> TickInterval(int ticks_per_second);

/// The most a world catches up on, by running the ticks it's behind back to
/// back.
inline constexpr std::chrono::seconds kMostBehind{1};

/// When the tick after one due at `due` is due, at `now` once it's over, an
/// interval on to stop drift and catch up. A world over kMostBehind behind, as
/// after a Redis wait, drops what it missed, which would replay the stall.
std::chrono::steady_clock::time_point NextTick(
    std::chrono::steady_clock::time_point due,
    std::chrono::steady_clock::time_point now,
    std::chrono::nanoseconds interval);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_TICK_H_
