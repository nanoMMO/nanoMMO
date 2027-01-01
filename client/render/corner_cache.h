#ifndef NANOMMO_CLIENT_RENDER_CORNER_CACHE_H_
#define NANOMMO_CLIENT_RENDER_CORNER_CACHE_H_

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// What was worked out for the last corners, by their place and normal. The
/// triangles of a surface share their corners, and those of a round one come
/// up about six times within a few hundred triangles.
template <typename Value>
class CornerCache {
 public:
  template <typename Work>
  Value Of(Vector3 at, Vector3 normal, const Work& work) {
    const std::array<float, 6> key = {at.x,     at.y,     at.z,
                                      normal.x, normal.y, normal.z};
    std::size_t hash = 0;
    for (const float part : key) {
      hash = hash * 0x9E3779B1U + std::bit_cast<uint32_t>(part);
    }
    Known& known = known_[(hash ^ hash >> 15U) % known_.size()];
    if (known.key != key) {
      known = {.key = key, .value = work()};
    }
    return known.value;
  }

 private:
  struct Known {
    // Equal to no key at first.
    std::array<float, 6> key{std::numeric_limits<float>::quiet_NaN()};
    Value value{};
  };
  std::vector<Known> known_ = std::vector<Known>(1024);
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CORNER_CACHE_H_
