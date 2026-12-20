#ifndef NANOMMO_COMMON_CONTENT_CAMPUS_H_
#define NANOMMO_COMMON_CONTENT_CAMPUS_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/campus.pb.h"
#include "common/terrain/lands.h"

namespace nanommo {

/// Campus Martius hours and bases in text format, or what's wrong, such as an
/// unknown field, no openings, a bad time of day, a fight of zero minutes or
/// lobbies and a fight over a day, or a base for no faction or two for one.
absl::StatusOr<campus::Campus> ParseCampus(std::string_view text);

/// An opening of Campus Martius, in UTC epoch seconds.
struct Opening {
  /// When its lobbies close and the fight starts, or 0 for an opening without
  /// lobbies, which starts with the fight.
  int64_t fights = 0;
  int64_t closes = 0;
};

/// The opening Campus Martius is in at `now`, by its hours, including
/// yesterday's past midnight, with the file's lobby minutes before the fight,
/// or an admin call, whichever closes later. Empty when closed and the call
/// is over.
std::optional<Opening> OpeningAt(const campus::Campus& campus, int64_t now,
                                 Opening called = {});

/// When Campus Martius closes, in UTC epoch seconds like `now`, if open then,
/// by its hours, including yesterday's past midnight, or an admin call until
/// `called`, whichever is later. Empty when closed or the call is over.
std::optional<int64_t> ClosesAt(const campus::Campus& campus, int64_t now,
                                int64_t called = 0);

/// When it next opens on its hours, after now, in seconds since the epoch.
int64_t NextOpening(const campus::Campus& campus, int64_t now);

/// The standard, by its id, or nullptr.
const campus::Point* PointOf(const campus::Campus& campus, uint32_t id);

/// Where the faction's players come into Campus Martius, and back to life, or
/// nothing for a faction without a base.
std::optional<Place> BaseOf(const campus::Campus& campus, uint32_t faction);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CAMPUS_H_
