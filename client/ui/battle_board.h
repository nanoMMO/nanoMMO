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

struct Rank {
  uint32_t faction = 0;
  uint32_t score = 0;
  uint32_t kills = 0;
  uint32_t towers = 0;
  uint32_t waiting = 0;

  friend bool operator==(const Rank&, const Rank&) = default;
};

/// By descending score, ties by ascending id.
std::vector<Rank> Ranked(const protocol::Battle& battle,
                         const std::map<uint32_t, factions::Faction>& factions);

/// Pairs of point id and owning faction, 0 while neutral.
std::vector<std::pair<uint32_t, uint32_t>> Standards(
    const protocol::Battle& battle, const campus::Campus& campus);

/// Returns the bottom edge of the board.
float DrawBattleBoard(const protocol::Battle& battle, const Content& content,
                      const Box& place);

/// Score of a guild war with left seconds to go. Returns the bottom edge.
float DrawWarBoard(const protocol::Guild& yours, uint32_t left,
                   const Box& place);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_BATTLE_BOARD_H_
