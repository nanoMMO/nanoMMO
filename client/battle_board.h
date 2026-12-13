#ifndef NANOMMO_CLIENT_BATTLE_BOARD_H_
#define NANOMMO_CLIENT_BATTLE_BOARD_H_

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "client/touch.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A faction on Campus Martius's board, by its id: its score, its kills and
/// its towers standing.
struct Rank {
  uint32_t faction = 0;
  uint32_t score = 0;
  uint32_t kills = 0;
  uint32_t towers = 0;

  friend bool operator==(const Rank&, const Rank&) = default;
};

/// Each of the factions as the battle has it, the highest score first, and
/// those level in the order of their ids. One that hasn't scored yet, killed
/// or kept a tower has none.
std::vector<Rank> Ranked(const protocol::Battle& battle,
                         const std::map<uint32_t, factions::Faction>& factions);

/// Each of Campus Martius's standards, by its id, in the campus file's order,
/// with the faction that holds it, or 0 while its warden does.
std::vector<std::pair<uint32_t, uint32_t>> Standards(
    const protocol::Battle& battle, const campus::Campus& campus);

/// Campus Martius's board, across the top of the screen, under the target's
/// frame: its name and the time it has left, under them each faction's mark,
/// name and score, the highest first, with its kills and towers standing
/// under them, and under those each standard's mark, in the colour of the
/// faction that holds it, and its name. Returns where what goes under it
/// starts, in pixels from the top of the screen.
float DrawBattleBoard(const protocol::Battle& battle, const Content& content,
                      const Box& place);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_BATTLE_BOARD_H_
