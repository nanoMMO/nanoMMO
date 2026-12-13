#ifndef NANOMMO_COMMON_CONTENT_CAMPUS_H_
#define NANOMMO_COMMON_CONTENT_CAMPUS_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "absl/status/statusor.h"
#include "common/content/campus.pb.h"
#include "common/terrain/lands.h"

namespace nanommo {

/// Campus Martius's hours and bases in text format, or what's wrong with them:
/// a field campus.proto doesn't have, no openings, one at a time of day that
/// isn't one, open for no minutes or for more than a day, a base for no
/// faction, or two bases for one.
absl::StatusOr<campus::Campus> ParseCampus(std::string_view text);

/// When Campus Martius closes, in seconds since the epoch, if it's open at now,
/// also in seconds since the epoch, in UTC: open on its hours, from one of its
/// openings today, or one yesterday that's still going after midnight, or
/// called open by an admin until called. Whichever closes later. Or nothing,
/// while it's closed. A call that's over by now opens nothing.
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
