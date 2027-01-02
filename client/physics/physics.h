#ifndef NANOMMO_CLIENT_PHYSICS_PHYSICS_H_
#define NANOMMO_CLIENT_PHYSICS_PHYSICS_H_

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "common/terrain/terrain.h"

namespace nanommo {

/// World space, meters.
struct Placing {
  Vector3 at{0.0f, 0.0f, 0.0f};
  Quaternion turn{0.0f, 0.0f, 0.0f, 1.0f};
};

/// Cosmetic rigid bodies in Jolt, which the server doesn't simulate.
class Physics {
 public:
  using Id = uint32_t;

  /// Limit on bodies. Dropping another one removes the oldest.
  static constexpr int kMost = 128;
  /// Limit on drops between two updates, since the broad phase of Jolt frees
  /// nodes in an update alone and aborts when they run out.
  static constexpr int kAtOnce = 2 * kMost;
  /// Limit on static bodies, apart from the lands.
  static constexpr int kStands = 48;

  Physics();
  ~Physics();

  Physics(const Physics&) = delete;
  Physics& operator=(const Physics&) = delete;

  /// Uses the terrains as the static ground. The bodies stay as long as one of
  /// the terrains does, by the seed and the middle. Returns whether they did.
  bool set_lands(std::span<const Terrain* const> terrains);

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

  /// nullopt if no land is set or the shape is invalid, and for the drops past
  /// kAtOnce.
  std::optional<Id> Drop(const Fall& fall);

  /// A static body that the dropped ones land on. nullopt as for Drop(), and
  /// past kStands.
  std::optional<Id> Stand(int shape, const Placing& where);

  /// Takes either kind. Also wakes the bodies in contact with it.
  void Remove(Id id);

  /// Of a dropped body. nullopt if it was removed.
  std::optional<Placing> At(Id id) const;

  int bodies() const { return static_cast<int>(dropped_.size()); }

  int awake() const;

  int steps() const { return steps_; }

  /// Puts bodies that tunneled through the ground back on it at rest.
  void Update(float seconds);

 private:
  struct World;
  struct Land {
    Terrain terrain;
    /// Static body of the terrain.
    Id ground = 0;
  };

  void Start();
  /// Of the closest land.
  float HeightAt(float x, float z) const;

  std::unique_ptr<World> world_;
  std::vector<Land> lands_;
  /// Oldest first.
  std::vector<Id> dropped_;
  std::vector<Id> standing_;
  int steps_ = 0;
  /// Since the last update of Jolt, if bodies came or went and how many were
  /// dropped.
  bool changed_ = false;
  int drops_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PHYSICS_PHYSICS_H_
