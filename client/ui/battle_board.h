#ifndef NANOMMO_CLIENT_UI_BATTLE_BOARD_H_
#define NANOMMO_CLIENT_UI_BATTLE_BOARD_H_

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "client/platform/touch.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A faction on Campus Martius's board, by its id.
struct Rank {
  uint32_t faction = 0;
  uint32_t score = 0;
  uint32_t kills = 0;
  uint32_t towers = 0;
  uint32_t waiting = 0;

  friend bool operator==(const Rank&, const Rank&) = default;
};

/// The highest score first, and those level in the order of their ids.
std::vector<Rank> Ranked(const protocol::Battle& battle,
                         const std::map<uint32_t, factions::Faction>& factions);

/// By id, with the faction that holds it, or 0 while its warden does.
std::vector<std::pair<uint32_t, uint32_t>> Standards(
    const protocol::Battle& battle, const campus::Campus& campus);

/// Returns where the board ends, in pixels from the top.
float DrawBattleBoard(const protocol::Battle& battle, const Content& content,
                      const Box& place);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BATTLE_BOARD_H_
