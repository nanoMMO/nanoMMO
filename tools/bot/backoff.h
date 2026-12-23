#ifndef NANOMMO_TOOLS_BOT_BACKOFF_H_
#define NANOMMO_TOOLS_BOT_BACKOFF_H_

#include <chrono>
#include <random>

namespace nanommo {

/// Exponential backoff from 1 s to 30 s, with jitter between half and all of
/// it.
std::chrono::milliseconds Backoff(int failed, std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BACKOFF_H_
