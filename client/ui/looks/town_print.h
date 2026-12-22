#ifndef NANOMMO_CLIENT_UI_LOOKS_TOWN_PRINT_H_
#define NANOMMO_CLIENT_UI_LOOKS_TOWN_PRINT_H_

#include <imgui.h>

#include "client/ui/looks/woodblock.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

/// Dashes along the land's roads.
void CutRoads(Woodblock& block, const world::Land& entry);

/// The town's streets, its wall, and a small shape to each building, by kind.
void CutTown(Woodblock& block, const Terrain& land, const world::Land& entry);

/// A tree by the foot of its trunk and half its width, on the block.
void CutTree(Woodblock& block, ImVec2 at, float half);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_TOWN_PRINT_H_
