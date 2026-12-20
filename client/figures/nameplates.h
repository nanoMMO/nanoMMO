#ifndef NANOMMO_CLIENT_FIGURES_NAMEPLATES_H_
#define NANOMMO_CLIENT_FIGURES_NAMEPLATES_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/telegraphs.h"
#include "client/ui/settings.h"

namespace nanommo {

/// In metres above a figure's feet, where its nameplate goes.
float Above(const Figure& figure);

/// Whether a figure has a nameplate over it: once its name has come, as names
/// come once a second, and not while it's a dead monster, which there's
/// nothing left to fight.
bool HasNameplate(const Figure& figure);

/// The mark before a player's name, or a herald's, in their faction's colour,
/// or none for one in no faction, or in one this client's content hasn't got.
std::optional<Color> FactionMark(const Figure& figure);

/// What the player's taking notice of, which says whose nameplates show:
/// the one the pointer's on, by Who, the one they've picked, and those the
/// settings show always.
struct Noticed {
  NameplateSettings settings;
  std::optional<uint64_t> pointed;
  uint32_t target = 0;
  uint32_t target_player = 0;
};

/// Whether the figure's name shows: while it's pointed at or picked, and
/// otherwise as the settings say for its kind, or for you. Over an NPC with a
/// quest for you, its mark shows anyway, so that it can be found.
bool ShowsName(const Figure& figure, const Noticed& noticed);

/// Names over figures that show one, with level and health per the settings,
/// NPCs aside, and a monster's coming skill as a filling bar. War foes and
/// rivals of rival_of are red, led by a faction diamond.
void DrawNameplates(const std::vector<Figure>& figures, const Camera3D& camera,
                    const std::map<uint32_t, Telegraph>& telegraphs = {},
                    std::string_view enemy = {}, uint32_t rival_of = 0,
                    const Noticed& noticed = {});

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_NAMEPLATES_H_
