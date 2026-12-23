#ifndef NANOMMO_SERVER_WORLD_TICK_H_
#define NANOMMO_SERVER_WORLD_TICK_H_

#include <chrono>

#include "absl/status/statusor.h"

namespace nanommo {

/// InvalidArgument unless positive.
absl::StatusOr<std::chrono::nanoseconds> TickInterval(int ticks_per_second);

/// Largest backlog that is made up by running ticks back to back.
inline constexpr std::chrono::seconds kMostBehind{1};

/// `due` plus the interval, to avoid drift. Skips ticks beyond kMostBehind.
std::chrono::steady_clock::time_point NextTick(
    std::chrono::steady_clock::time_point due,
    std::chrono::steady_clock::time_point now,
    std::chrono::nanoseconds interval);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_TICK_H_
