#ifndef NANOMMO_CLIENT_UI_LOOKS_WOODCUT_H_
#define NANOMMO_CLIENT_UI_LOOKS_WOODCUT_H_

#include <imgui.h>

#include "client/ui/looks/view.h"

namespace nanommo::looks {

/// Ink from a block cut with a knife. The windows are printed sheets.
void DrawWoodcutHud(ImDrawList* draw, const View& view, const Type& type);
void DrawWoodcutBag(ImDrawList* draw, const View& view, const Type& type,
                    ImVec2 at);
void DrawWoodcutQuests(ImDrawList* draw, const View& view, const Type& type,
                       ImVec2 at);

}  // namespace nanommo::looks

#endif  // NANOMMO_CLIENT_UI_LOOKS_WOODCUT_H_
