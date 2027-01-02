#ifndef NANOMMO_SERVER_WORLD_BROODS_H_
#define NANOMMO_SERVER_WORLD_BROODS_H_

#include <chrono>
#include <cstdint>
#include <map>

#include "entt/entity/registry.hpp"

#include "common/content/campus.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/paths.h"

namespace nanommo {

class Field;
class Scene;

/// Small guardians in Campus Martius. The guardian of a standard sends out a
/// group on a timer, for the faction that holds it. They march to the nearest
/// standard that the faction doesn't hold and attack rivals on the way.
///
/// ```
///     held standard                             other standard
///     ( guardian ) o  --- Paths::Route() --->  o ( boss )
///                  o                           stays there, and marches on
///                  start on a ring around      once the faction takes it
///                  the barrier
/// ```
///
/// They fall when their time is up, or when the faction loses the standard they
/// came from. World::Act() moves them and lets them fight, as it does the
/// bosses.
class Broods {
 public:
  Broods(Scene& scene, Field& field) : scene_(scene), field_(field) {}

  void Step(std::chrono::nanoseconds time, Paths& paths);

 private:
  /// Counts down the timers of the standards, and sends out those that are due.
  void Release(std::chrono::nanoseconds time);
  void Send(const campus::Point& from, uint32_t faction);
  /// Ends the ones whose time is up, and removes the bodies after a while.
  void Age(std::chrono::nanoseconds time);
  /// Plans the way of one that has none. At most one per step, since a search
  /// over the field is the expensive part.
  void Lead(Paths& paths);
  /// Moves them out of the barriers and the towers, which a monster passes.
  void KeepOut();

  /// The nearest standard that `faction` doesn't hold, or nullptr.
  const campus::Point* GoalOf(uint32_t faction, Position from) const;
  /// On the ring around a standard, in the direction of `towards`, by
  /// Spawned::place.
  Position AtTheRing(const campus::Point& point, Place towards,
                     uint32_t place) const;

  Scene& scene_;
  Field& field_;
  /// Time to the next group, by standard. Starts when a faction takes it.
  std::map<uint32_t, std::chrono::nanoseconds> next_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_BROODS_H_
