#ifndef NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_
#define NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_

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

/// The land's atmosphere under the server's sky, its sun or moon placed by the
/// time of day, with nearer fog in weather. The Crypt keeps its night but takes
/// the weather, and with the time of day off a land looks its own.
Atmosphere AtmosphereUnder(int land, const protocol::Sky& sky,
                           const Showing& showing);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_DAYLIGHT_H_
