#ifndef NANOMMO_SERVER_WORLD_WEATHER_H_
#define NANOMMO_SERVER_WORLD_WEATHER_H_

#include <cstdint>
#include <optional>

#include "common/content/world.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// At most one spell per slot, starting with it.
inline constexpr int64_t kSlotMs = 15 * 60 * 1000;
inline constexpr int64_t kShortestSpellMs = 6 * 60 * 1000;

/// How long a spell takes to come, and to go, in milliseconds.
inline constexpr int64_t kRampMs = 90 * 1000;

/// A day starts from 0 at midnight, and the wind is in m/s east and south.
struct SkyOverride {
  std::optional<float> day;
  std::optional<protocol::Weather> weather;
  float strength = 0.0f;
  std::optional<protocol::Point> wind;
};

/// Lets go of it after /time auto.
void Pin(SkyOverride& sky, const protocol::SetTime& time);

/// Lets go of both after /weather auto.
void Pin(SkyOverride& sky, const protocol::SetWeather& weather);

/// Worked out from the land and the time, for all servers to agree.
protocol::Sky SkyAt(int land, int64_t unix_ms, const SkyOverride& fixed = {});

int64_t UnixMs();

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_WEATHER_H_
