#ifndef NANOMMO_CLIENT_FIGURES_PETS_H_
#define NANOMMO_CLIENT_FIGURES_PETS_H_

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/figures/lazy_characters.h"
#include "client/figures/summons.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class Mounts;
class Weather;

/// The pets that walk with players, and the animals of a town that players
/// stroke. The server sends what a player wears, and each client moves the
/// pets separately.
///
/// A pet stays away while its owner rides, flies or swims, and forms again next
/// to them on the ground.
class Pets {
 public:
  struct Frame {
    /// Seconds.
    float clock = 0.0f;
    float seconds = 0.0f;
    /// The camera's.
    Vector3 target{};
    /// The ground at x and z in meters, or null outside of the lands.
    std::function<const Terrain*(float, float)> ground;
    const Mounts& mounts;
    /// The bodies of animals among the NPCs, by kind.
    const LazyCharacters& animals;
    Weather& weather;
  };

  /// The body of a pet, by its item.
  void Learn(uint32_t item, LazyCharacters::Build build) {
    looks_.Add(item, std::move(build));
  }
  /// Null for an item that isn't a pet.
  const Characters* LooksOf(uint32_t item) const { return looks_.Find(item); }

  /// Moves the pets after their owners among `figures`, and turns those who
  /// stroke an animal to it.
  void Update(std::vector<Figure>& figures, const Frame& frame);

  /// The pet of a player, or null without one to see.
  const Figure* Of(uint32_t player) const;

  /// Calls `visit` with the item and the figure of the pets in view.
  void ForEach(
      const std::function<void(uint32_t item, const Figure& pet)>& visit) const;

  /// Drops the bodies, before they are learned from other content.
  void Forget() { looks_.clear(); }

 private:
  /// An owner without a pet has one too, with 0 as the item.
  struct Pet {
    Summons summons;
    Figure figure;
    /// Radians that its owner has turned to it.
    float turned = 0.0f;
    /// Risen since its owner began to stroke it.
    int hearts = 0;

    bool there() const { return summons.item != 0; }
    bool seen() const { return there() && figure.dissolve < 1.0f; }
  };

  /// The item of the pet that `owner` wears, or 0.
  uint32_t WornBy(const Figure& owner) const;
  /// WornBy(), or 0 while the owner is where a pet can't follow.
  uint32_t Wanted(const Figure& owner, const Pet& pet,
                  const Frame& frame) const;
  /// Calls and dismisses `pet` until it is the wanted one.
  void Summon(Pet& pet, const Figure& owner, bool known, const Frame& frame);
  /// Raises the animals whose id is in `petted` to the hands on them.
  void Raise(std::vector<Figure>& figures, const std::set<uint32_t>& petted,
             const Frame& frame);

  LazyCharacters looks_;
  /// By Who() of the owner.
  std::map<uint64_t, Pet> pets_;
  /// By the id of the NPC.
  std::map<uint32_t, Petting> pettings_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_PETS_H_
