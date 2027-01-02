#ifndef NANOMMO_CLIENT_SCENERY_SKIES_H_
#define NANOMMO_CLIENT_SCENERY_SKIES_H_

#include <functional>
#include <map>
#include <optional>
#include <span>
#include <utility>

#include <raylib.h>

#include "client/scenery/air_shares.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/daylight.h"
#include "client/scenery/weather.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/place.h"
#include "common/terrain/tiles.h"

namespace nanommo {

/// The sky, the light and the weather around the camera, from those of the
/// lands there. A land has separate weather, which clears up to the seam with
/// the next one (WeatherShare()). The wind and the time of day are those of all
/// lands.
///
/// ```
///   BlendAt(target) --> AirShares --> AirOver(land) of each land --> Blend()
///                                          ^                           |
///   Set() --> SkyBlend of the land here ---'                         Air()
/// ```
class Skies {
 public:
  /// The last sky from the server, which is that of the land where the player
  /// is. The lands have their default look before the first call.
  void Set(const protocol::Sky& sky, const Showing& showing) {
    sent_ = sky;
    showing_ = showing;
  }

  /// Changes the air of a land after the time of day and the weather. For
  /// films.
  void set_adjust(std::function<void(Atmosphere&)> adjust) {
    adjust_ = std::move(adjust);
  }

  /// `here` is the land at the camera's target `at`, and `shares` are those of
  /// the lands around it.
  void Update(int here, std::span<const LandShare> shares, Place at,
              float seconds);

  /// Takes the next sky and the next shares at once.
  void Reset();

  /// What falls at the camera's target, between two weathers and two lands. For
  /// the sounds, which keep the time of day with the setting off.
  const protocol::Sky& falling() const { return falling_; }

  /// The same as drawn, at noon if days and nights are off.
  const protocol::Sky& shown() const { return shown_; }

  /// Along x and z, in m/s.
  Vector2 wind() const { return {shown_.wind_x(), shown_.wind_z()}; }

  /// Whether rain and snow are drawn.
  bool falls() const { return sent_.has_value() && showing_.weather; }

  const AirShares& shares() const { return shares_; }

  /// See Darkness(). 0 for a land without nights.
  float DarknessIn(int land) const;

  /// The air at the camera's target. `wetness` is that of the ground, from 0 to
  /// 1, and `sight` how far the settings let the player see, in meters.
  Atmosphere Air(float wetness, float sight) const;

  /// The part of a land in it, under as much of the land's weather as is out.
  Atmosphere AirOver(int land, float wetness, float sight) const;

 private:
  std::optional<protocol::Sky> sent_;
  Showing showing_;
  std::function<void(Atmosphere&)> adjust_;
  /// The wind and the time of day in it are those of all lands.
  SkyBlend blend_;
  AirShares shares_;
  /// The weather of the lands in shares_, by land. That of a land stays as it
  /// was once the camera's target has left it.
  std::map<int, SkyBlend> over_;
  protocol::Sky falling_;
  protocol::Sky shown_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SKIES_H_
