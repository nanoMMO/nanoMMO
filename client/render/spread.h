#ifndef NANOMMO_CLIENT_RENDER_SPREAD_H_
#define NANOMMO_CLIENT_RENDER_SPREAD_H_

#include <functional>

namespace nanommo {

/// Runs fn for each of 0 to n - 1, over up to eight of the machine's cores
/// where it has threads, as a browser's build doesn't. Each i is one thread's
/// alone, and Spread returns once all are done.
void Spread(int n, const std::function<void(int)>& fn);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SPREAD_H_
