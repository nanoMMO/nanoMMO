#ifndef NANOMMO_CLIENT_RENDER_SPREAD_H_
#define NANOMMO_CLIENT_RENDER_SPREAD_H_

#include <functional>

namespace nanommo {

/// Runs fn for 0 to n - 1 over up to eight cores, and waits for them all.
void Spread(int n, const std::function<void(int)>& fn);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SPREAD_H_
