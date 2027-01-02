#ifndef NANOMMO_TOOLS_BOT_OUTING_H_
#define NANOMMO_TOOLS_BOT_OUTING_H_

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "common/content/monsters.h"
#include "common/content/world.pb.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Places of a land that the bots visit, read from the town and the terrain.
struct Sights {
  struct View {
    Place at;
    /// Unit vector out of the front. (0, 0) for one that shows on all sides.
    Place front;
    /// Meters from `at` to the closest place to stand in front of it.
    float out = 0.0f;
  };
  std::vector<View> shops;
  /// The clockwork figures and the fountain, the violinist several times.
  std::vector<View> shows;
  std::vector<std::vector<Place>> streets;
  /// Hunting grounds.
  struct Ground {
    Place middle;
    float inner = 0.0f;
    float outer = 0.0f;
  };
  std::vector<Ground> grounds;
};

Sights SightsOf(const world::Land& land, const Terrain& terrain);

/// What a group does while it doesn't follow.
struct Outing {
  enum class Kind { kHunt, kShow, kShop, kWalk };

  struct Stop {
    Place at;
    /// What to look at there.
    std::optional<Place> face;
    /// Reached at a walk along a street, instead of on a path at a run.
    bool walks = false;
    /// Seconds.
    float rest = 0.0f;
  };

  Kind kind = Kind::kHunt;
  std::vector<Stop> stops;
};

/// The members of a group get the same outing for a `turn`, each with a
/// separate place at the stops.
Outing PlanOuting(const Sights& sights, const Terrain& terrain, uint32_t number,
                  uint32_t turn);

/// Land where the bot's group spends a turn, see TurnOf(). `land` and the lands
/// next to it in a joined world are equally likely.
int LandOfTurn(int land, uint32_t number, uint32_t turn);

/// Living monster within `reach` meters, up to three levels above the bot, or
/// 0. Bosses and peaceful ones don't count. number spreads the bots over the
/// closest three.
uint32_t Prey(const MonsterTable& table,
              const std::map<uint32_t, protocol::Monster>& monsters, Place at,
              float reach, uint32_t level, uint32_t number);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_OUTING_H_
