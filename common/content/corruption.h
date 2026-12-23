#ifndef NANOMMO_COMMON_CONTENT_CORRUPTION_H_
#define NANOMMO_COMMON_CONTENT_CORRUPTION_H_

#include <cstdint>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/corruption.pb.h"

namespace nanommo {

/// Meters. The client's map of a patch has room for this radius.
inline constexpr float kMostBlighted = 7.0f;

/// The most health lost at a time, a fifth of a player's, and the shortest time
/// between.
inline constexpr float kMostHurt = 0.2f;
inline constexpr uint32_t kSoonestHurtMs = 200;

absl::StatusOr<corruption::Corruption> ParseCorruption(std::string_view text);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CORRUPTION_H_
