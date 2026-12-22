#ifndef NANOMMO_CLIENT_FIGURES_LIMBS_H_
#define NANOMMO_CLIENT_FIGURES_LIMBS_H_

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/physics/physics.h"
#include "common/content/monsters.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The parts that come off monsters as they're hurt and fall as rigid bodies.
/// A monster's share of its health says which are off, and the server knows
/// of none of it.
class Limbs {
 public:
  /// In seconds, from when a piece comes off to when it crumbles as the dead
  /// do.
  static constexpr float kLies = 8.0f;
  /// With this many on the ground, a new one has the oldest crumble early.
  static constexpr int kMany = Physics::kMost * 3 / 4;

  struct Part {
    int bone = 0;
    /// In percent. It comes off at that share of the health or less.
    uint32_t health = 0;
    /// In meters from the bone's joint, unturned.
    std::vector<Vector3> corners;
    Color color = WHITE;
  };

  /// Where a piece started to crumble, for its flakes.
  struct Crumb {
    Vector3 at{0.0f, 0.0f, 0.0f};
    /// In meters.
    float reach = 0.0f;
    Color color = WHITE;
  };

  /// Where a bone's joint of a figure is in the world.
  using Placer = std::function<Placing(const Figure&, int)>;

  /// Drops the pieces of the land before.
  void set_land(const Terrain& terrain);

  /// What comes off a kind of monster. `falls_apart` has the last of it come
  /// off as the monster dies.
  void Learn(uint32_t kind, const std::vector<Part>& parts, bool falls_apart);

  /// For kinds read again.
  void Forget();

  /// Drops what has come off since the last call, moves what's falling, and
  /// says in each figure's `loose` what it has lost.
  void Update(std::vector<Figure>& figures, const Placer& placed,
              float seconds);

  /// Those of the last Update.
  const std::vector<Crumb>& crumbled() const { return crumbled_; }

  const Physics& physics() const { return physics_; }

 private:
  struct Shaped {
    int bone = 0;
    uint32_t health = 0;
    Color color = WHITE;
    int shape = 0;
    /// In meters from its joint.
    float reach = 0.0f;
  };
  struct Kind {
    std::vector<Shaped> parts;
    bool falls_apart = false;
  };
  struct Lost {
    /// Its place among the kind's parts.
    int part = 0;
    /// None for one that's gone, or was before the monster came into sight.
    std::optional<Physics::Id> body;
    Placing where;
    /// In seconds.
    float age = 0.0f;
    bool crumbling = false;
    uint64_t dropped = 0;
  };
  struct Monster {
    uint32_t kind = 0;
    Vector3 at{0.0f, 0.0f, 0.0f};
    std::vector<Lost> lost;
    uint64_t seen = 0;
  };

  void Drop(const Figure& figure, const Shaped& part, Vector3 velocity,
            const Placer& placed, Lost& lost);
  void Release(Monster& monster);

  std::map<uint32_t, Kind> kinds_;
  std::map<uint32_t, Monster> monsters_;
  Physics physics_;
  std::vector<Crumb> crumbled_;
  uint64_t updates_ = 0;
  uint64_t drops_ = 0;
};

/// A body's pieces as its kind's looks have them.
std::vector<Limbs::Part> LimbsOf(const monsters::Body& body,
                                 const Characters& looks);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_LIMBS_H_
