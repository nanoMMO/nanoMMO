#ifndef NANOMMO_COMMON_CONTENT_FIGURES_H_
#define NANOMMO_COMMON_CONTENT_FIGURES_H_

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "google/protobuf/repeated_ptr_field.h"

#include "common/content/figures.pb.h"

namespace nanommo {

absl::Status CheckPart(const figures::Part& part);

absl::StatusOr<figures::Figures> ParseFigures(std::string_view text);

/// What a player looks like under their clothes, the same on all clients.
struct Features {
  /// As 0xRRGGBBAA.
  uint32_t skin = 0xFFFFFFFF;
  uint32_t hair_color = 0xFFFFFFFF;
  /// An index into the figures' hairs, or -1 when there are none.
  int hair = -1;
  /// The rig's build, or none for the one the player's id picks.
  std::optional<uint32_t> build;
  /// The color of their clothes, or none for the one the player's id picks.
  std::optional<uint32_t> shirt;
};
Features FeaturesOf(const figures::Figures& figures, uint32_t id);

/// The parts, with a right-hand twin after each mirrored one.
std::vector<figures::Part> Unfold(
    const google::protobuf::RepeatedPtrField<figures::Part>& parts);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_FIGURES_H_
