#ifndef NANOMMO_TOOLS_BOT_BACKOFF_H_
#define NANOMMO_TOOLS_BOT_BACKOFF_H_

#include <chrono>
#include <random>

namespace nanommo {

/// How long a bot waits to log in again after `failed` failures in a row, a
/// second doubling up to thirty, of which a random half to all, letting bots
/// dropped together come back apart.
std::chrono::milliseconds Backoff(int failed, std::mt19937& random);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_BACKOFF_H_
