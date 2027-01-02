#ifndef NANOMMO_CLIENT_SCENERY_AIR_SHARES_H_
#define NANOMMO_CLIENT_SCENERY_AIR_SHARES_H_

#include <span>
#include <vector>

#include "common/terrain/place.h"
#include "common/terrain/tiles.h"

namespace nanommo {

/// Shares of the lands in the sky, the light and the weather. They glide after
/// those at the camera's target, which a fast flyer changes within a moment.
///
/// ```
///   share  1        .-------  at the place
///                  /   .----  Of()
///                 /  .'
///          0 ----'.-'
///                 |<->| kLag
/// ```
class AirShares {
 public:
  /// Seconds in which they go about two thirds of the way.
  static constexpr float kLag = 0.8f;

  /// `shares` are those at a place and add up to 1. The first ones, and those
  /// of a place far from the last, are taken at once.
  void Update(std::span<const LandShare> shares, Place at, float seconds);
  void Reset() { shares_.clear(); }

  /// Without lands at 0. They add up to 1.
  const std::vector<LandShare>& all() const { return shares_; }
  float Of(int land) const;
  /// The land with the largest share.
  int Most() const;

 private:
  Place at_;
  std::vector<LandShare> shares_;
};

/// How far the weather of a land with this share is out, from 0 to 1. The sky
/// clears where two lands meet, since the two have separate weather.
///
/// ```
///   weather  1 ------.             .------ 1
///                     '.         .'
///            0          '-------'          0
///   share    1         0.5     0.5         1
/// ```
float WeatherShare(float share);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_AIR_SHARES_H_
