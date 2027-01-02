#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_ROOMS_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_ROOMS_H_

#include <vector>

#include "client/scenery/castle/parts.h"
#include "client/scenery/castle/shades.h"
#include "common/content/castle.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// Daylight that comes in at a window, in square meters.
struct Daylight {
  Vector3 at;
  Vector3 in;
  float area;
};

/// One floor of a wing from inside, or all of a hall.
void AddRooms(Works& works, const Quarry& quarry, const castle::Castle& castle,
              const CastlePlan& plan, const Storeys& storeys, int wing,
              int storey, std::vector<Daylight>& daylight);

std::vector<Daylight> DaylightOf(const CastleRing& ring);

/// Lights the corners by the lamps and the windows that no wall hides, with the
/// shadows of what stands in the room, and splits large faces under them.
void Bake(Works& works, const std::vector<Lamp>& lamps,
          const std::vector<Daylight>& daylight, const CastlePlan& plan,
          const std::vector<Blocker>& blockers, float tallest);

/// The same for the outsides of walls and towers that stand in a room of the
/// castle, such as a stair tower's in the hall next to it.
void BakeWithin(Masonry& masonry, const std::vector<Lamp>& lamps,
                const std::vector<Daylight>& daylight,
                const castle::Castle& castle, const CastlePlan& plan,
                const std::vector<Blocker>& blockers);

/// The light of what burns in the open, which shows once it's dark.
void BakeNight(Masonry& masonry, const std::vector<Lamp>& lamps);

/// A wall walk's paving between the parapets, or a flat roof's.
void AddWalks(Works& works, const Quarry& quarry, const castle::Castle& castle);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_ROOMS_H_
