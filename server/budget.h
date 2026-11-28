#ifndef NANOMMO_SERVER_BUDGET_H_
#define NANOMMO_SERVER_BUDGET_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "server/interest.h"
#include "server/remembered.h"
#include "server/world.h"

namespace nanommo {

/// The bytes of players and monsters that go whole in a client's world each
/// tick, those in the player's fight first, and then the most owed, as Ryzom's
/// frontend fills its 332: two datagrams' worth, 48 KB a second.
constexpr std::size_t kBudget = 2400;

/// The most ids in a piece of ids, at five bytes each at most, so that the
/// piece fits in a datagram, with the client's own part.
constexpr int kMostIds = 128;

/// How much more a piece is owed for each tick it waits, at its distance
/// from the client's player, in metres: as Ryzom's frontend has it, ten
/// thousand over the distance in millimetres, from a tenth of a metre
/// (Olivier Cado, 2002). Twice as near, twice as often.
float Growth(float distance);

/// The players and monsters in the worlds of a tick, by how each went:
/// whole, by its id as the client has it, or held back by the budget.
struct Tally {
  std::size_t whole = 0;
  std::size_t still = 0;
  std::size_t held = 0;
};

/// What goes to the player's client in this world, the world Remembered has
/// started, as pieces. The players and monsters in view that the client
/// doesn't have as they are, or whose name is due, go whole, with their names
/// if they're due: those in the player's fight whatever the budget, and the
/// rest the most owed first, until the budget's spent. The rest go by their
/// ids, in pieces of their own, which come first: those it has as they are in
/// still_players and still_monsters, and those the budget held back in
/// held_players and held_monsters. Each is counted in the tally.
std::vector<std::string_view> Choose(
    Remembered& remembered, const View& view, uint32_t you,
    const Player& player,
    const absl::flat_hash_map<uint32_t, Serialized>& players,
    const absl::flat_hash_map<uint32_t, Serialized>& monsters,
    std::size_t budget, std::vector<std::string>& ids, Tally& tally);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_BUDGET_H_
