#ifndef NANOMMO_SERVER_WORLD_TICK_H_
#define NANOMMO_SERVER_WORLD_TICK_H_

#include <chrono>

#include "absl/status/statusor.h"

namespace nanommo {

/// An InvalidArgument error if it isn't positive.
absl::StatusOr<std::chrono::nanoseconds> TickInterval(int ticks_per_second);

/// The most a world catches up on, by running ticks back to back.
inline constexpr std::chrono::seconds kMostBehind{1};

/// An interval after `due`, which stops drift. Past kMostBehind, it drops the
/// ticks it missed.
std::chrono::steady_clock::time_point NextTick(
    std::chrono::steady_clock::time_point due,
    std::chrono::steady_clock::time_point now,
    std::chrono::nanoseconds interval);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_TICK_H_
