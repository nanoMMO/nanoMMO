#ifndef NANOMMO_COMMON_CONTENT_CAMPUS_H_
#define NANOMMO_COMMON_CONTENT_CAMPUS_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/campus.pb.h"
#include "common/terrain/lands.h"

namespace nanommo {

absl::StatusOr<campus::Campus> ParseCampus(std::string_view text);

/// In UTC epoch seconds.
struct Opening {
  /// When the lobbies close, or 0 for an opening without them.
  int64_t fights = 0;
  int64_t closes = 0;
};

/// The opening at `now`, by the hours or an admin's call, the later to close.
std::optional<Opening> OpeningAt(const campus::Campus& campus, int64_t now,
                                 Opening called = {});

/// When it closes in UTC epoch seconds, where `called` is an admin's call.
std::optional<int64_t> ClosesAt(const campus::Campus& campus, int64_t now,
                                int64_t called = 0);

/// In UTC epoch seconds.
int64_t NextOpening(const campus::Campus& campus, int64_t now);

const campus::Point* PointOf(const campus::Campus& campus, uint32_t id);

std::optional<Place> BaseOf(const campus::Campus& campus, uint32_t faction);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CAMPUS_H_
