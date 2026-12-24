#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_ROTUNDA_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_ROTUNDA_H_

#include "client/scenery/castle/model.h"
#include "common/content/campus.pb.h"
#include "common/content/factions.pb.h"

namespace nanommo {

/// Heights of a lobby room in meters over the sea.
///
/// ```
///            ___( oculus )___     crown
///         .-'                '-.
///   _____|______________________|____  dome
///        |  []   []  []   []    |     drum with windows
///   _____|______________________|____  eaves
///   |    #    #    #    #    #      |  columns with flags between them
///   |____#____#____#____#____#______|  floor
/// ```
struct RotundaHeights {
  float floor = 0.0f;
  float eaves = 0.0f;
  float dome = 0.0f;
  float crown = 0.0f;
};

RotundaHeights HeightsOf(const campus::Room& room, float floor);

/// The y of the dome at a distance from the axis, or the eaves outside of it.
float CeilingAt(const campus::Room& room, const RotundaHeights& heights,
                float from_axis);

/// The room as RoomOf() has its walls and columns, with a dome and with the
/// flags of the faction. The outer walls go down to `bottom`.
CastleModel RotundaOf(const campus::Campus& campus,
                      const factions::Faction& faction, float floor,
                      float bottom);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_ROTUNDA_H_
