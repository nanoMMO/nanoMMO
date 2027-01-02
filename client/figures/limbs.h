#ifndef NANOMMO_CLIENT_FIGURES_LIMBS_H_
#define NANOMMO_CLIENT_FIGURES_LIMBS_H_

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/figures/topple.h"
#include "client/physics/physics.h"
#include "common/content/monsters.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The parts that come off monsters and towers as they're hurt and fall as
/// rigid bodies.
/// The share of health left to a monster says which are off, and the server
/// knows of none of it.
class Limbs {
 public:
  /// In seconds, from when a piece comes off to when it crumbles as the dead
  /// do.
  static constexpr float kLies = 8.0f;
  /// The same for the stones of a tower.
  static constexpr float kRubbleLies = 20.0f;
  /// With this many on the ground, a new one has the oldest crumble early.
  static constexpr int kMany = Physics::kMost * 3 / 4;

  struct Part {
    int bone = 0;
    /// In percent. It comes off at that share of the health or less.
    uint32_t health = 0;
    /// In meters from the bone's joint, unturned.
    std::vector<Vector3> corners;
    Color color = WHITE;
    /// In the color of the figure.
    bool dyed = true;
  };

  /// Where a piece started to crumble, for the flakes.
  struct Crumb {
    Vector3 at{0.0f, 0.0f, 0.0f};
    /// In meters.
    float reach = 0.0f;
    Color color = WHITE;
  };

  /// Where a bone's joint of a figure is in the world.
  using Placer = std::function<Placing(const Figure&, int)>;

  /// Drops the pieces if none of the lands before are among them.
  void set_lands(std::span<const Terrain* const> terrains);

  /// What comes off a kind of monster. `falls_apart` has the last of it come
  /// off as the monster dies.
  void Learn(uint32_t kind, const std::vector<Part>& parts, bool falls_apart);

  /// The stones of a tower topple as one away from the last blow. `stump` has
  /// the corners of the convex shapes that stay, in meters from the foot.
  void LearnTower(uint32_t kind, const std::vector<Part>& stones,
                  const std::vector<std::vector<Vector3>>& stump);

  /// For kinds read again.
  void Forget();

  /// Drops what has come off since the last call, moves what's falling, and
  /// says in each figure's `loose` what it has lost.
  void Update(std::vector<Figure>& figures, const Placer& placed,
              float seconds);

  /// Those of the last Update.
  const std::vector<Crumb>& crumbled() const { return crumbled_; }

  /// Those of the last Update.
  const std::vector<Topple>& toppled() const { return toppled_; }

  const Physics& physics() const { return physics_; }

 private:
  struct Shaped {
    int bone = 0;
    uint32_t health = 0;
    Color color = WHITE;
    bool dyed = true;
    int shape = 0;
    /// In meters from the joint.
    float reach = 0.0f;
  };
  struct Kind {
    std::vector<Shaped> parts;
    bool falls_apart = false;
    bool topples = false;
    float lies = kLies;
    /// Shapes of what stays of a tower.
    std::vector<int> stump;
  };
  struct Lost {
    /// The place among the kind's parts.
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
    std::vector<Physics::Id> stump;
    float lies = kLies;
    uint64_t seen = 0;
  };

  std::vector<Shaped> ShapesOf(const std::vector<Part>& parts);
  void Drop(const Figure& figure, const Shaped& part, Vector3 velocity,
            bool topples, const Placer& placed, Lost& lost);
  void Release(Monster& monster);

  std::map<uint32_t, Kind> kinds_;
  std::map<uint32_t, Monster> monsters_;
  Physics physics_;
  std::vector<Crumb> crumbled_;
  std::vector<Topple> toppled_;
  uint64_t updates_ = 0;
  uint64_t drops_ = 0;
};

/// A body's pieces as the looks of the kind have them.
std::vector<Limbs::Part> LimbsOf(const monsters::Body& body,
                                 const Characters& looks);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_LIMBS_H_
