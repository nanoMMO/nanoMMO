#ifndef NANOMMO_CLIENT_BATTLE_BOARD_H_
#define NANOMMO_CLIENT_BATTLE_BOARD_H_

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "content/factions.h"
#include "protocol/nanommo.pb.h"

namespace nanommo {

/// Each of the factions, by its id, with its kills in the battle, the most
/// first, and those level in the order of their ids. One that hasn't killed
/// yet has none.
std::vector<std::pair<uint32_t, uint32_t>> Ranked(
    const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions);

/// Campus Martius's board, across the top of the screen, under the target's
/// frame: its name and the time it has left, and under them, each faction's
/// mark, name and kills, the most first.
void DrawBattleBoard(const protocol::Battle& battle,
                     const std::map<uint32_t, factions::Faction>& factions);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_BATTLE_BOARD_H_
