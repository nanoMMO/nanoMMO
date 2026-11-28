#ifndef NANOMMO_CLIENT_BATTLE_BOARD_H_
#define NANOMMO_CLIENT_BATTLE_BOARD_H_

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "content/content.h"
#include "protocol/nanommo.pb.h"

namespace nanommo {

/// Each of the factions, by its id, with its kills in the battle, the most
/// first, and those level in the order of their ids. One that hasn't killed
/// yet has none.
std::vector<std::pair<uint32_t, uint32_t>> Ranked(
    const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions);

/// Each of Campus Martius's standards, by its id, in the campus file's order,
/// with the faction that holds it, or 0 while its warden does.
std::vector<std::pair<uint32_t, uint32_t>> Standards(
    const protocol::Battle& battle, const campus::Campus& campus);

/// Campus Martius's board, across the top of the screen, under the target's
/// frame: its name and the time it has left, under them each faction's mark,
/// name and kills, the most first, and under those each standard's mark, in
/// the colour of the faction that holds it, and its name. Returns where what
/// goes under it starts, in pixels from the top of the screen.
float DrawBattleBoard(const protocol::Battle& battle, const Content& content);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_BATTLE_BOARD_H_
