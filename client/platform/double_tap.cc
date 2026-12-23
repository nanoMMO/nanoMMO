#include "client/platform/double_tap.h"

#include <array>
#include <cstddef>
#include <optional>
#include <utility>

namespace nanommo {

std::optional<int> DoubleTap::Update(const std::array<bool, kKeys>& down,
                                     float seconds) {
  since_ += seconds;
  if (since_ > kWithin) {
    first_.reset();
  }
  std::optional<int> tapped;
  for (int key = 0; key < kKeys; ++key) {
    const auto index = static_cast<std::size_t>(key);
    if (!down[index] || std::exchange(down_[index], down[index])) {
      down_[index] = down[index];
      continue;
    }
    if (first_ == key) {
      tapped = key;
      first_.reset();
    } else {
      first_ = key;
      since_ = 0.0f;
    }
  }
  return tapped;
}

}  // namespace nanommo
