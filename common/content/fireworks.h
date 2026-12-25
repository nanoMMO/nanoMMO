#ifndef NANOMMO_COMMON_CONTENT_FIREWORKS_H_
#define NANOMMO_COMMON_CONTENT_FIREWORKS_H_

#include <cstdint>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/fireworks.pb.h"

namespace nanommo {

/// Stars of all layers of a firework, which bounds the vertices per frame.
inline constexpr uint32_t kMostStars = 240;

absl::StatusOr<fireworks::Fireworks> ParseFireworks(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_FIREWORKS_H_
