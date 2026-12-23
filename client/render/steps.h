#ifndef NANOMMO_CLIENT_RENDER_STEPS_H_
#define NANOMMO_CLIENT_RENDER_STEPS_H_

#include <ranges>

namespace nanommo {

/// `from`, `from + step`, `from + 2 * step` and so on, below `to`.
inline auto Steps(float from, float to, float step) {
  return std::views::iota(0) | std::views::transform([from, step](int k) {
           return from + static_cast<float>(k) * step;
         }) |
         std::views::take_while([to](float at) { return at < to; });
}

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_STEPS_H_
