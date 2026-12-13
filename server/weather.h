#ifndef NANOMMO_SERVER_WEATHER_H_
#define NANOMMO_SERVER_WEATHER_H_

#include <cstdint>
#include <optional>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// From one midnight to the next, in milliseconds of the wall clock.
inline constexpr int64_t kDayMs = 40 * 60 * 1000;

/// The weather comes in spells, at most one in each slot of this many
/// milliseconds, starting at the slot's start and lasting from the shortest
/// to the whole slot. The rest of the slot is clear.
inline constexpr int64_t kSlotMs = 15 * 60 * 1000;
inline constexpr int64_t kShortestSpellMs = 6 * 60 * 1000;

/// How long a spell takes to come, and to go, in milliseconds.
inline constexpr int64_t kRampMs = 90 * 1000;

/// What game masters have pinned over a land, which stays until they let go:
/// the time of day, from 0 at midnight, the weather, at a strength from 0 to
/// 1, and the wind, in metres a second east and south.
struct SkyOverride {
  std::optional<float> day;
  std::optional<protocol::Weather> weather;
  float strength = 0.0f;
  std::optional<protocol::Point> wind;
};

/// Pins the time of day, or lets go of it, after /time auto.
void Pin(SkyOverride& sky, const protocol::SetTime& time);

/// Pins the weather, the wind, or both, or lets go of both, after /weather
/// auto.
void Pin(SkyOverride& sky, const protocol::SetWeather& weather);

/// The sky over a land, by its place in the lands, at a moment of the wall
/// clock, in milliseconds since 1970. It's worked out from those two alone,
/// so every server that runs the land agrees, even after a restart, and
/// there's nothing to save. What a game master fixed stays as they fixed it.
protocol::Sky SkyAt(int land, int64_t unix_ms, const SkyOverride& fixed = {});

/// Now, by the wall clock, in milliseconds since 1970.
int64_t UnixMs();

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WEATHER_H_
