#ifndef NANOMMO_CLIENT_SCENERY_LOW_CLOUDS_H_
#define NANOMMO_CLIENT_SCENERY_LOW_CLOUDS_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/territory.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Clouds around the coast of a land, lower than the floating islands, for the
/// view from above. See Sky for those over the islands.
class LowClouds {
 public:
  /// Meters around the middle of the land that stay clear, for the view of the
  /// town.
  static constexpr float kClear = 150.0f;
  /// Meters back and forth.
  static constexpr float kDrift = 14.0f;

  struct Spot {
    Vector3 at{};
    /// Direction of the length and of the drift.
    Vector2 along{};
    float length = 0.0f;
    uint32_t seed = 0;
  };

  /// The same for the same terrain.
  static std::vector<Spot> Spots(const Terrain& terrain);

  LowClouds(ProgramPool& programs, const Terrain& terrain);
  ~LowClouds();

  LowClouds(const LowClouds&) = delete;
  LowClouds& operator=(const LowClouds&) = delete;

  /// Writes depth. `aloft` is from AloftAt().
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere, float seconds,
            float aloft) const;

  /// Leaves out the clouds over another land.
  void set_territory(const Territory& territory) { territory_ = territory; }

  const Program& program() const { return program_; }

 private:
  struct Cloud {
    Spot spot;
    /// In radians.
    float phase = 0.0f;
    /// A meter long.
    Model model{};
  };

  Program program_;
  std::vector<Cloud> clouds_;
  Territory territory_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_LOW_CLOUDS_H_
