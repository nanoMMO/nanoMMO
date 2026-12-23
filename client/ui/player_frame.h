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

/// Health bar on a touch screen. Returns true on a click.
bool DrawPlayerOnTouch(const std::vector<Figure>& figures,
                       const protocol::World& world, const Box& place);

/// The same above the hotbar, with the experience bar at
/// the bottom of the screen.
bool DrawPlayerOverHotbar(const std::vector<Figure>& figures,
                          const protocol::World& world, const Box& hotbar);

/// Frame of the target monster or duel opponent, with boss phases and the
/// attack being telegraphed.
bool DrawTargetFrame(const std::vector<Figure>& figures, uint32_t target,
                     uint32_t target_player, const Box& place,
                     const MonsterTable& monsters,
                     const std::map<uint32_t, Telegraph>& telegraphs);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PLAYER_FRAME_H_
