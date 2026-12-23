#ifndef NANOMMO_CLIENT_UI_LOOKS_TOWN_PRINT_H_
#define NANOMMO_CLIENT_UI_LOOKS_TOWN_PRINT_H_

#include <imgui.h>

#include "client/ui/looks/woodblock.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

void CutRoads(Woodblock& block, const world::Land& entry);
/// Over the roads and the water.
void CutBridges(Woodblock& block, const Terrain& land);

void CutTown(Woodblock& block, const Terrain& land, const world::Land& entry);

void CutCrossing(Woodblock& block, const world::Land& entry);

/// at is the foot of the trunk and half the half width, in pixels of the block.
void CutTree(Woodblock& block, ImVec2 at, float half);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_TOWN_PRINT_H_
