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

/// Your health on a phone. Returns whether the player clicked it.
bool DrawPlayerOnTouch(const std::vector<Figure>& figures,
                       const protocol::World& world, const Box& place);

/// The same over the hotbar, with your experience along the screen's foot.
bool DrawPlayerOverHotbar(const std::vector<Figure>& figures,
                          const protocol::World& world, const Box& hotbar);

/// The monster you picked, or in a duel, the player, with a boss's phases and
/// the blow a monster winds up.
bool DrawTargetFrame(const std::vector<Figure>& figures, uint32_t target,
                     uint32_t target_player, const Box& place,
                     const MonsterTable& monsters,
                     const std::map<uint32_t, Telegraph>& telegraphs);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PLAYER_FRAME_H_
