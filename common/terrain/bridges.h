#ifndef NANOMMO_COMMON_TERRAIN_BRIDGES_H_
#define NANOMMO_COMMON_TERRAIN_BRIDGES_H_

#include <functional>
#include <utility>
#include <vector>

#include "common/terrain/storeys.h"

namespace nanommo {

/// Arched footbridge, the floor of storey 1 between its rails. The client
/// builds its mesh from the same functions. Meters.
///
/// ```
///             ___-----___         rise over the line between the ends
///   from __---    |  |   ---__ to
///   ~~~~~ hole    piles   hole ~~~~~  no ground where a walker has no headroom
/// ```
struct Bridge {
  /// kRamps is a slope up, a level middle and a slope down.
  enum class Style { kArch, kRamps };

  static constexpr int kStorey = 1;
  /// Height of the handrail above the deck.
  static constexpr float kRail = 1.0f;
  /// Radius of a pile.
  static constexpr float kPile = 0.13f;
  /// Distance of a way in from the end of the deck.
  static constexpr float kApproach = 1.6f;

  float from_x = 0.0f;
  float from_z = 0.0f;
  float to_x = 0.0f;
  float to_z = 0.0f;
  /// Between the middles of the rails.
  float width = 2.8f;
  float rise = 1.6f;
  Style style = Style::kArch;

  /// Heights of the ends above the sea, and distances from the start to each
  /// pair of piles. Set by the terrain.
  float from_height = 0.0f;
  float to_height = 0.0f;
  std::vector<float> piles;

  float length() const;

  /// Converts a distance from the start and to the right of the middle.
  std::pair<float, float> At(float along, float across) const;
  /// Inverse of At().
  std::pair<float, float> Along(float x, float z) const;

  /// Height of the deck above the sea, linear between the points of Profile().
  float Height(float along) const;

  /// Evenly spaced heights from end to end.
  std::vector<float> Profile() const;

  /// Largest slope of the deck, with ends of the same height.
  float Steepest() const;

  /// Distance to the deck and `before` meters in front of its ends, 0 inside.
  float Away(float x, float z, float before) const;
};

/// Height of the ground at x, z.
using GroundHeight = std::function<float(float x, float z)>;

/// Positions of the piles, about every 3.5 m where the deck is high enough.
std::vector<float> PilesOf(const Bridge& bridge, const GroundHeight& ground);

/// Deck, rails and piles. The bridge needs its heights and piles.
StoreyPlan PlanOf(const Bridge& bridge, const GroundHeight& ground);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_BRIDGES_H_
