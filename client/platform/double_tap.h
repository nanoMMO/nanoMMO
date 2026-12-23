#ifndef NANOMMO_CLIENT_PLATFORM_DOUBLE_TAP_H_
#define NANOMMO_CLIENT_PLATFORM_DOUBLE_TAP_H_

#include <array>
#include <optional>

namespace nanommo {

/// Finds the second of two quick presses of the same key.
///
/// ```
///   down   __--__--____     both edges within kWithin, tapped at the second
///   down   __--------__--   further apart, a new first press
/// ```
class DoubleTap {
 public:
  static constexpr int kKeys = 4;

  /// Seconds between the two presses.
  static constexpr float kWithin = 0.22f;

  /// Once per frame, with the keys that are down. Returns the index of the key,
  /// in the frame of its second press.
  std::optional<int> Update(const std::array<bool, kKeys>& down, float seconds);

 private:
  std::array<bool, kKeys> down_{};
  std::optional<int> first_;
  float since_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_DOUBLE_TAP_H_
