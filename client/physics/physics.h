#ifndef NANOMMO_CLIENT_PHYSICS_PHYSICS_H_
#define NANOMMO_CLIENT_PHYSICS_PHYSICS_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

/// In meters in the world.
struct Placing {
  Vector3 at{0.0f, 0.0f, 0.0f};
  Quaternion turn{0.0f, 0.0f, 0.0f, 1.0f};
};

/// Rigid bodies in Jolt, for show. The server knows nothing about them.
class Physics {
 public:
  using Id = uint32_t;

  /// How many bodies there are at most. One more takes the oldest away.
  static constexpr int kMost = 64;

  Physics();
  ~Physics();

  Physics(const Physics&) = delete;
  Physics& operator=(const Physics&) = delete;

  /// The ground of a land, which drops the bodies of the land before.
  void set_land(const Terrain& terrain);

  /// The hull of the points, in meters from where its bodies are placed.
  /// std::nullopt for points too few for one, or all in a line.
  std::optional<int> Shape(const std::vector<Vector3>& points);

  struct Fall {
    int shape = 0;
    Placing from;
    /// In m/s and radians a second.
    Vector3 velocity{0.0f, 0.0f, 0.0f};
    Vector3 spin{0.0f, 0.0f, 0.0f};
  };

  /// Removes the bodies and forgets the shapes, for shapes made anew.
  void Forget();

  /// std::nullopt without a land.
  std::optional<Id> Drop(const Fall& fall);

  /// Wakes what lay on it.
  void Remove(Id id);

  /// std::nullopt for a body that's gone.
  std::optional<Placing> At(Id id) const;

  int bodies() const { return static_cast<int>(dropped_.size()); }

  /// Those that move. The rest sleep until something touches them.
  int awake() const;

  /// How many times the bodies have been moved on. None are taken while all
  /// of them sleep.
  int steps() const { return steps_; }

  /// A body whose middle has got under the ground is put back on it, at rest.
  void Update(float seconds);

 private:
  struct World;
  std::unique_ptr<World> world_;
  std::optional<Terrain> land_;
  /// The oldest first.
  std::vector<Id> dropped_;
  int steps_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PHYSICS_PHYSICS_H_
