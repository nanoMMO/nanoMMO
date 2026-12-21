#ifndef NANOMMO_TOOLS_BOT_BACKOFF_H_
#define NANOMMO_TOOLS_BOT_BACKOFF_H_

#include <chrono>
#include <random>

namespace nanommo {

/// Doubles from a second up to thirty, and takes a random half to all of it.
std::chrono::milliseconds Backoff(int failed, std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BACKOFF_H_
