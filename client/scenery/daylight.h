#ifndef NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_
#define NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_

#include <array>
#include <cstdint>

#include "client/scenery/atmosphere.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// From 0 by day to 1 by night.
float Darkness(float day);

/// Up in the east at 0.25, and down in the west at 0.75.
std::array<float, 3> SunAt(float day);

struct Showing {
  bool day_night = true;
  bool weather = true;
};

/// Lights it by the biome's glow, discs and grades. night goes from 0 to 1.
void Paint(Atmosphere& a, const world::Biome& biome, float night);

/// From 0 to 1, by how wet the land still is, how hard it rains and the height
/// of the sun, as a share of the way to overhead.
float Rainbow(float wetness, float raining, float height);

/// The moon goes through its phases in this many nights.
inline constexpr int kMoonNights = 8;
float MoonPhase(int64_t unix_ms);

/// going is the weather that's leaving, under the sky's own.
Atmosphere AtmosphereUnder(int land, const protocol::Sky& sky,
                           const Showing& showing,
                           const protocol::Sky& going = protocol::Sky());

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_
