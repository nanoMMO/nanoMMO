#ifndef NANOMMO_COMMON_CONTENT_CAMPUS_H_
#define NANOMMO_COMMON_CONTENT_CAMPUS_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/campus.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"

namespace nanommo {

absl::StatusOr<campus::Campus> ParseCampus(std::string_view text);

/// A scheduled or called opening of Campus Martius. UTC, Unix seconds.
struct Opening {
  /// End of the lobby phase, or 0 for an opening without lobbies.
  int64_t fights = 0;
  int64_t closes = 0;
};

/// The opening in progress at `now`. Of the schedule and `called`, an admin's
/// opening, the one that closes later wins.
std::optional<Opening> OpeningAt(const campus::Campus& campus, int64_t now,
                                 Opening called = {});

/// UTC, Unix seconds. `called` is when an admin's opening closes, or 0.
std::optional<int64_t> ClosesAt(const campus::Campus& campus, int64_t now,
                                int64_t called = 0);

/// UTC, Unix seconds.
int64_t NextOpening(const campus::Campus& campus, int64_t now);

const campus::Point* PointOf(const campus::Campus& campus, uint32_t id);

/// Where a faction starts and comes back.
std::optional<Position> BaseOf(const campus::Campus& campus, uint32_t faction);

/// On a polygon whose sides are a meter from the middle, by the share of the
/// way round it from the middle of the side towards +z.
Place AlongWalls(uint32_t sides, float share);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CAMPUS_H_
