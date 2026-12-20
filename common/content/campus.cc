#include "common/content/campus.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <string_view>

#include "absl/strings/str_cat.h"

#include "common/content/text.h"

namespace nanommo {

namespace {

constexpr int64_t kDay = 24 * 60 * 60;
constexpr uint32_t kMinutesInADay = 24 * 60;

// The midnight before now, in UTC, which has no leap seconds in unix time, so
// each of its days is kDay long.
int64_t MidnightBefore(int64_t now) { return now - (now % kDay + kDay) % kDay; }

int64_t SecondsInto(const campus::Time& time) {
  return int64_t{time.hour()} * 60 * 60 + int64_t{time.minute()} * 60;
}

}  // namespace

absl::StatusOr<campus::Campus> ParseCampus(std::string_view text) {
  campus::Campus campus;
  const absl::Status parsed = ParseText(text, campus);
  if (!parsed.ok()) {
    return parsed;
  }
  if (campus.openings().empty()) {
    return absl::InvalidArgumentError("Campus Martius never opens");
  }
  for (const campus::Time& time : campus.openings()) {
    if (time.hour() > 23 || time.minute() > 59) {
      return absl::InvalidArgumentError(
          absl::StrCat("Campus Martius opens at ", time.hour(), ":",
                       time.minute(), ", which isn't a time of day"));
    }
  }
  // A window longer than a day would still be open as the next one opens.
  if (campus.minutes() == 0 ||
      campus.lobby_minutes() + campus.minutes() > kMinutesInADay) {
    return absl::InvalidArgumentError(
        "Campus Martius is open for no minutes, or for more than a day");
  }
  std::set<uint32_t> points;
  for (const campus::Point& point : campus.points()) {
    if (point.id() == 0 || point.name().empty()) {
      return absl::InvalidArgumentError(
          "Campus Martius has a standard without an id or a name");
    }
    if (!points.insert(point.id()).second) {
      return absl::InvalidArgumentError(absl::StrCat(
          "Campus Martius has two standards with the id ", point.id()));
    }
  }
  std::set<uint32_t> factions;
  for (const campus::Base& base : campus.bases()) {
    if (base.faction() == 0) {
      return absl::InvalidArgumentError(
          "Campus Martius has a base for no faction");
    }
    if (!factions.insert(base.faction()).second) {
      return absl::InvalidArgumentError(absl::StrCat(
          "Campus Martius has two bases for faction ", base.faction()));
    }
  }
  return campus;
}

std::optional<Opening> OpeningAt(const campus::Campus& campus, int64_t now,
                                 Opening called) {
  std::optional<Opening> window;
  if (called.closes > now) {
    window = called;
  }
  const int64_t lobby = int64_t{campus.lobby_minutes()} * 60;
  const int64_t midnight = MidnightBefore(now);
  for (const campus::Time& time : campus.openings()) {
    for (const int64_t day : {midnight - kDay, midnight}) {
      const int64_t opens = day + SecondsInto(time);
      const int64_t until = opens + lobby + int64_t{campus.minutes()} * 60;
      if (opens <= now && now < until &&
          until > (window ? window->closes : 0)) {
        window =
            Opening{.fights = lobby > 0 ? opens + lobby : 0, .closes = until};
      }
    }
  }
  return window;
}

std::optional<int64_t> ClosesAt(const campus::Campus& campus, int64_t now,
                                int64_t called) {
  const std::optional<Opening> window =
      OpeningAt(campus, now, {.closes = called});
  return window ? std::optional<int64_t>(window->closes) : std::nullopt;
}

int64_t NextOpening(const campus::Campus& campus, int64_t now) {
  int64_t next = std::numeric_limits<int64_t>::max();
  const int64_t midnight = MidnightBefore(now);
  for (const campus::Time& time : campus.openings()) {
    for (const int64_t day : {midnight, midnight + kDay}) {
      const int64_t opens = day + SecondsInto(time);
      if (opens > now) {
        next = std::min(next, opens);
      }
    }
  }
  return next;
}

const campus::Point* PointOf(const campus::Campus& campus, uint32_t id) {
  for (const campus::Point& point : campus.points()) {
    if (point.id() == id) {
      return &point;
    }
  }
  return nullptr;
}

std::optional<Place> BaseOf(const campus::Campus& campus, uint32_t faction) {
  for (const campus::Base& base : campus.bases()) {
    if (base.faction() == faction) {
      return Place{.x = base.x(), .z = base.z()};
    }
  }
  return std::nullopt;
}

}  // namespace nanommo
