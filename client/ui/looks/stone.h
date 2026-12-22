#ifndef NANOMMO_CLIENT_UI_LOOKS_STONE_H_
#define NANOMMO_CLIENT_UI_LOOKS_STONE_H_

#include <imgui.h>

#include "client/ui/looks/view.h"

namespace nanommo::looks {

/// Basalt in flat faces, with brass set in what's cut into it. What runs hot
/// changes, and what has set is ready.
void DrawStoneHud(ImDrawList* draw, const View& view, const Type& type);
void DrawStoneBag(ImDrawList* draw, const View& view, const Type& type,
                  ImVec2 at);
void DrawStoneQuests(ImDrawList* draw, const View& view, const Type& type,
                     ImVec2 at);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_STONE_H_
