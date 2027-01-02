#ifndef NANOMMO_SERVER_WORLD_BLIGHTS_H_
#define NANOMMO_SERVER_WORLD_BLIGHTS_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <random>
#include <string_view>
#include <vector>

#include "common/content/corruption.h"
#include "common/content/world.h"
#include "common/terrain/blight.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Corrupted ground of a copy of a land, or of a tile. Patches come up at
/// random places and go again.
///
/// ```
///   grown
///     1 |       ____________
///       |      /            \         1 is the full size
///     0 |_____/              \_____________/
///         rest  rises  stays  rises   rest
/// ```
class Blights {
 public:
  /// Kept clear, from the edge. Meters.
  struct Circle {
    Place middle;
    float reach = 0.0f;
  };

  Blights() = default;

  /// `clear` is the ground that patches keep away from, besides the town, the
  /// buildings and the roads. Their ids go up from `first`.
  Blights(corruption::Ground ground, const world::Land& land,
          std::vector<Circle> clear, uint32_t first = 1);

  void Step(std::chrono::nanoseconds time, const Terrain& terrain,
            std::mt19937& random);

  const std::vector<Blighted>& patches() const { return patches_; }

  const corruption::Ground& ground() const { return ground_; }

  /// The patches, for a path to go round.
  std::vector<Shunned> Around() const;

  /// Whether a patch of a radius can come up at a place.
  bool Fits(const Terrain& terrain, Place at, float radius) const;

  /// Adds a patch, which starts to rise.
  void Raise(Place at, float radius, std::mt19937& random);

 private:
  struct Road {
    std::vector<Place> through;
    float half = 0.0f;
  };
  struct Life {
    std::chrono::nanoseconds age{0};
    std::chrono::nanoseconds stays{0};
  };

  /// Meters from the edge of the closest road, or infinity.
  float FromRoads(Place at) const;

  corruption::Ground ground_;
  std::vector<Road> roads_;
  std::vector<Circle> clear_;
  std::vector<Blighted> patches_;
  /// By index in patches_.
  std::vector<Life> lives_;
  std::optional<std::chrono::nanoseconds> rest_;
  uint32_t next_ = 1;
};

/// The settings of a land, or nullptr without patches there.
const corruption::Ground* GroundOf(const corruption::Corruption& corruption,
                                   std::string_view land);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_BLIGHTS_H_
