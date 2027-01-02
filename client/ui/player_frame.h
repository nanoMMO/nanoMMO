#ifndef NANOMMO_CLIENT_UI_PLAYER_FRAME_H_
#define NANOMMO_CLIENT_UI_PLAYER_FRAME_H_

#include <cstdint>
#include <map>
#include <vector>

#include "client/figures/animator.h"
#include "client/figures/telegraphs.h"
#include "client/platform/touch.h"
#include "common/content/monsters.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Returns true on a click, like the functions below.
bool DrawPlayerOnTouch(const std::vector<Figure>& figures,
                       const protocol::World& world, const Box& place);

/// Upper edge of the health bar that DrawPlayerOverHotbar() draws.
float HealthTop(const Box& hotbar);

/// With the experience bar at the bottom of the screen. `dash` is the share of
/// the dash's cooldown that has passed, or of the flight that a mount has left.
bool DrawPlayerOverHotbar(const std::vector<Figure>& figures,
                          const protocol::World& world, const Box& hotbar,
                          float dash);

/// For a monster or a duel opponent. With `factions`, a player has the name and
/// the emblem of their faction. `boss` is another one than the target, or
/// nullptr, and has a second row at `under`.
bool DrawTargetFrame(const std::vector<Figure>& figures, uint32_t target,
                     uint32_t target_player, const Box& place,
                     const MonsterTable& monsters,
                     const std::map<uint32_t, Telegraph>& telegraphs,
                     const std::map<uint32_t, factions::Faction>* factions,
                     const Figure* boss, const Box& under);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PLAYER_FRAME_H_
