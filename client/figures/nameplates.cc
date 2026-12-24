#include "client/figures/nameplates.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <raymath.h>

#include "client/i18n/names.h"
#include "client/render/picking.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/plates.h"
#include "client/ui/theme.h"

namespace nanommo {

float Above(const Figure& figure) {
  if (figure.npc && figure.height > 0.0f) {
    return figure.height + 0.4f;
  }
  return figure.monster ? std::max(1.9f, figure.height + 0.3f) : 2.35f;
}

std::optional<Color> FactionMark(const Figure& figure) {
  if (figure.faction == 0 || figure.faction_color.a == 0) {
    return std::nullopt;
  }
  return figure.faction_color;
}

bool HasNameplate(const Figure& figure) {
  // A dead monster's goes at once, and a player's once it has crumbled.
  return !figure.name.empty() &&
         !(figure.monster && figure.to == protocol::MOTION_DEAD) &&
         figure.dissolve < 1.0f;
}

float EmblemShown(const Figure& figure) {
  constexpr float kFade = 0.5f;
  return figure.to == protocol::MOTION_DEAD
             ? std::clamp(1.0f - figure.to_time / kFade, 0.0f, 1.0f)
             : 1.0f;
}

bool ShowsName(const Figure& figure, const Noticed& noticed) {
  if (noticed.pointed && *noticed.pointed == Who(figure)) {
    return true;
  }
  if (Picked(figure, noticed.target, noticed.target_player)) {
    return true;
  }
  const NameplateSettings& always = noticed.settings;
  if (figure.you) {
    return always.yours;
  }
  if (figure.npc) {
    return always.npcs;
  }
  return figure.monster ? always.monsters : always.players;
}

}  // namespace nanommo
