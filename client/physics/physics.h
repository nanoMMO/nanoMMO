#ifndef NANOMMO_CLIENT_PHYSICS_PHYSICS_H_
#define NANOMMO_CLIENT_PHYSICS_PHYSICS_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

/// World space, meters.
struct Placing {
  Vector3 at{0.0f, 0.0f, 0.0f};
  Quaternion turn{0.0f, 0.0f, 0.0f, 1.0f};
};

/// Cosmetic rigid bodies in Jolt. Client only, the
/// server doesn't simulate them.
class Physics {
 public:
  using Id = uint32_t;

  /// Limit on bodies. Dropping another one removes the oldest.
  static constexpr int kMost = 64;

  Physics();
  ~Physics();

  Physics(const Physics&) = delete;
  Physics& operator=(const Physics&) = delete;

  /// Uses the terrain as the static ground and removes all bodies.
  void set_land(const Terrain& terrain);

  /// Convex hull of points in body space, in meters. nullopt if degenerate.
  std::optional<int> Shape(const std::vector<Vector3>& points);

  struct Fall {
    int shape = 0;
    Placing from;
    /// m/s and rad/s.
    Vector3 velocity{0.0f, 0.0f, 0.0f};
    Vector3 spin{0.0f, 0.0f, 0.0f};
  };

  /// Removes all bodies and shapes. Shape ids become invalid.
  void Forget();

  /// nullopt if no land is set or the shape is invalid.
  std::optional<Id> Drop(const Fall& fall);

  /// Also wakes the bodies in contact with it.
  void Remove(Id id);

  /// nullopt if the body was removed.
  std::optional<Placing> At(Id id) const;

  int bodies() const { return static_cast<int>(dropped_.size()); }

  /// Bodies that aren't asleep.
  int awake() const;

  /// Simulation steps so far. No steps run while all bodies sleep.
  int steps() const { return steps_; }

  /// Steps the simulation. Bodies that tunneled through the ground
  /// are put back on it at rest.
  void Update(float seconds);

 private:
  struct World;
  std::unique_ptr<World> world_;
  std::optional<Terrain> land_;
  /// Oldest first.
  std::vector<Id> dropped_;
  int steps_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PHYSICS_PHYSICS_H_
