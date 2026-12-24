#ifndef NANOMMO_CLIENT_FIGURES_NAMEPLATES_H_
#define NANOMMO_CLIENT_FIGURES_NAMEPLATES_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/telegraphs.h"
#include "client/ui/settings.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// In meters above a figure's feet.
float Above(const Figure& figure);

/// A name comes once a second, and a dead monster has no plate.
bool HasNameplate(const Figure& figure);

/// Opacity of the emblem over a player in a battle. Fades from the moment of
/// death.
float EmblemShown(const Figure& figure);

/// std::nullopt for no faction, or for one this client doesn't know.
std::optional<Color> FactionMark(const Figure& figure);

/// pointed is by Who.
struct Noticed {
  NameplateSettings settings;
  std::optional<uint64_t> pointed;
  uint32_t target = 0;
  uint32_t target_player = 0;
  /// A name hides behind a wall of it, and keeps out of these boxes on the
  /// screen.
  const Terrain* land = nullptr;
  const protocol::Party* party = nullptr;
  std::vector<ImVec4> taken;
  /// In a battle, players have the emblem of their faction and no name.
  const std::map<uint32_t, factions::Faction>* emblems = nullptr;
};

bool ShowsName(const Figure& figure, const Noticed& noticed);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_NAMEPLATES_H_
