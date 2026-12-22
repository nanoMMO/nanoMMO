#ifndef NANOMMO_CLIENT_UI_LOOKS_CLOTH_H_
#define NANOMMO_CLIENT_UI_LOOKS_CLOTH_H_

#include <imgui.h>

#include "client/ui/looks/view.h"

namespace nanommo::looks {

/// Dyed wool cut with shears and sewn on, where stitches count what's done.
void DrawClothHud(ImDrawList* draw, const View& view, const Type& type);
void DrawClothBag(ImDrawList* draw, const View& view, const Type& type,
                  ImVec2 at);
void DrawClothSkills(ImDrawList* draw, const View& view, const Type& type,
                     ImVec2 at);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_CLOTH_H_
