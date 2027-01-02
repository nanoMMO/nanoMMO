#ifndef NANOMMO_CLIENT_FIGURES_MOUNTS_H_
#define NANOMMO_CLIENT_FIGURES_MOUNTS_H_

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/figures/lazy_characters.h"
#include "client/figures/summons.h"
#include "common/content/items.pb.h"
#include "common/content/monsters.pb.h"

namespace nanommo {

class Weather;

/// The body with the mount's saddle, bridle and reins on it.
monsters::Body Tacked(monsters::Body body, const items::Mount& mount);

/// The mounts of the riders in view. The server sends what a player wears, and
/// a mount among it is under them from then on.
///
/// ```
///  Summons::since    + kGathering  + kGettingOnFrom  + kGettingOn
///  mount                 |------------ forms ------------|
///  rider                               |---- gets on ----|
///
///  Summons::left     + kGettingOff
///  rider    |- gets off -|
/// ```
class Mounts {
 public:
  struct Frame {
    /// Seconds.
    float clock = 0.0f;
    /// The camera's.
    Vector3 target{};
    /// With the bodies of the riders.
    const Characters& people;
    Weather& weather;
  };

  /// The body of a mount, by item.
  void Learn(uint32_t item, LazyCharacters::Build build) {
    looks_.Add(item, std::move(build));
  }
  /// Null for an item that isn't a mount.
  const Characters* LooksOf(uint32_t item) const { return looks_.Find(item); }

  /// The mount among what a rider wears, or 0. The dead have none.
  uint32_t WornBy(const Figure& rider) const;

  /// Puts the riders among `figures` into their saddles. `before` has the
  /// figures of the last frame.
  void Seat(std::vector<Figure>& figures, const std::vector<Figure>& before,
            const Frame& frame);

  /// By item. Those whose rider is off stay until they have crumbled.
  const std::vector<std::pair<uint32_t, Figure>>& all() const { return all_; }

  /// The backs under those who sit, by Who() of the rider, for their cloaks.
  const std::map<uint64_t, Limb>& backs() const { return backs_; }

  /// Drops the mounts of a land that the camera has left.
  void Clear() { ridden_.clear(); }

  /// Drops the bodies too, before they are learned from other content.
  void Forget();

 private:
  struct Ridden {
    Summons summons;
    /// As last drawn.
    Figure mount;
    /// The rider still wore it in this frame.
    bool worn = true;
  };

  void Ride(Figure& rider, const std::vector<Figure>& before,
            const Frame& frame);
  /// Out of a saddle that `last` has in the last moments of a ride.
  void GetOff(Figure& rider, const Ridden& last, const Frame& frame);
  /// Moves a rider `share` of the way from the ground to the saddle.
  void Lift(Figure& rider, uint32_t item, const Figure& mount, float share,
            const Characters& people);
  /// Leaves the mounts to the petals whose riders got off or are gone.
  void Leave(const Frame& frame);

  LazyCharacters looks_;
  /// By Who() of the rider.
  std::map<uint64_t, Ridden> ridden_;
  std::vector<std::pair<uint32_t, Figure>> all_;
  std::map<uint64_t, Limb> backs_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_MOUNTS_H_
