#ifndef NANOMMO_CLIENT_RENDER_SPREAD_H_
#define NANOMMO_CLIENT_RENDER_SPREAD_H_

#include <functional>

namespace nanommo {

/// Parallel for over [0, n) on up to eight threads. Blocks until all are done.
void Spread(int n, const std::function<void(int)>& fn);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_SPREAD_H_
