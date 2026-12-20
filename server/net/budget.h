#ifndef NANOMMO_SERVER_NET_BUDGET_H_
#define NANOMMO_SERVER_NET_BUDGET_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "absl/container/flat_hash_map.h"

#include "common/protocol/parts.h"
#include "server/net/interest.h"
#include "server/net/remembered.h"
#include "server/world/world.h"

namespace nanommo {

/// The bytes of players and monsters that go whole in a client's world each
/// tick, those in the player's fight first, and then the most owed, as Ryzom's
/// frontend fills its 332: two datagrams' worth, 48 KB a second.
constexpr std::size_t kBudget = 2400;

/// The most ids in a piece of ids, at five bytes each at most, so that the
/// piece fits in a datagram, with the client's own part.
constexpr int kMostIds = 128;

/// How much more a piece is owed per tick it waits at `distance` metres, ten
/// thousand over the millimetres from 0.1 m up as in Ryzom's frontend (Olivier
/// Cado, 2002), twice as often at half the distance.
float Growth(float distance);

/// The players and monsters in the worlds of a tick, by how each went:
/// whole, by its id as the client has it, or held back by the budget.
struct Tally {
  std::size_t whole = 0;
  std::size_t still = 0;
  std::size_t held = 0;
};

/// Pieces for the client in the world Remembered started, ids first for still_*
/// and held_* units, then changed or name-due units in view whole, the player's
/// fight always and the rest most owed first, which the budget counts at
/// their size from the origin. Each is tallied.
std::vector<Piece> Choose(
    Remembered& remembered, const View& view, uint32_t you,
    const Player& player,
    const absl::flat_hash_map<uint32_t, Serialized>& players,
    const absl::flat_hash_map<uint32_t, Serialized>& monsters, Origin origin,
    std::size_t budget, std::vector<std::string>& ids, Tally& tally);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_BUDGET_H_
