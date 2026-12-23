#ifndef NANOMMO_SERVER_WORLD_WEATHER_H_
#define NANOMMO_SERVER_WORLD_WEATHER_H_

#include <cstdint>
#include <optional>

#include "common/content/world.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Milliseconds. A slot has at most one weather spell, at its start.
inline constexpr int64_t kSlotMs = 15 * 60 * 1000;
inline constexpr int64_t kShortestSpellMs = 6 * 60 * 1000;

/// Milliseconds to fade a spell in, and out.
inline constexpr int64_t kRampMs = 90 * 1000;

/// day is in [0, 1) from midnight. wind is in m/s, x east and z south.
struct SkyOverride {
  std::optional<float> day;
  std::optional<protocol::Weather> weather;
  float strength = 0.0f;
  std::optional<protocol::Point> wind;
};

/// /time auto clears it.
void Pin(SkyOverride& sky, const protocol::SetTime& time);

/// /weather auto clears the weather and the wind.
void Pin(SkyOverride& sky, const protocol::SetWeather& weather);

/// Deterministic from the land and the time, so that all servers agree.
protocol::Sky SkyAt(int land, int64_t unix_ms, const SkyOverride& fixed = {});

int64_t UnixMs();

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WEATHER_H_
