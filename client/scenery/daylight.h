#ifndef NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_
#define NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_

#include <cstdint>

#include "client/scenery/atmosphere.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// How dark it is at that time of day, from 0 all day to 1 all night, going
/// between the two at dawn and dusk.
float Darkness(float day);

/// Towards the sun at that time of day: up from the east at 0.25, overhead,
/// though a little to the south, at noon, and down in the west at 0.75.
std::array<float, 3> SunAt(float day);

/// What turns on and off: the time of day, and the weather.
struct Showing {
  bool day_night = true;
  bool weather = true;
};

/// Lights the atmosphere in the biome's glow: a cool light from the sky and a
/// warm one from the ground, a sun that warms as it gets low, and a rim of
/// light that grows then, with a night as dark as `night`, from 0 to 1. The
/// biome's discs say how its sun and moon look, and its grades the colour
/// grade, the night's as dark as `night`.
void Paint(Atmosphere& a, const world::Biome& biome, float night);

/// How far through its nights the moon is at that time of the wall clock, from
/// new at 0 through full at 0.5, which turns at noon and keeps one moon
/// through a night, and goes round in kMoonNights.
inline constexpr int kMoonNights = 8;
float MoonPhase(int64_t unix_ms);

/// The land's atmosphere under the server's sky, its sun or moon placed by the
/// time of day, with nearer fog in weather. The Crypt keeps its night but takes
/// the weather, and with the time of day off a land looks its own. A weather
/// that's going, as much as is left of it, lies under the sky's own.
Atmosphere AtmosphereUnder(int land, const protocol::Sky& sky,
                           const Showing& showing,
                           const protocol::Sky& going = protocol::Sky());

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_
