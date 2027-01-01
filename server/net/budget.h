#ifndef NANOMMO_SERVER_NET_BUDGET_H_
#define NANOMMO_SERVER_NET_BUDGET_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "common/protocol/parts.h"
#include "server/net/remembered.h"
#include "server/net/serialized.h"
#include "server/world/world.h"

namespace nanommo {

/// Bytes per client per tick, two datagrams. 48 KB/s at 20 Hz.
constexpr std::size_t kBudget = 2400;

/// At up to 5 bytes per id, a full list and the player's part fit in a
/// datagram.
constexpr int kMostIds = 128;

/// Units per list of moves, small enough to fill the end of a datagram.
constexpr int kMostMoved = 32;

/// Approximate bytes of a position update.
constexpr std::size_t kMovedSize = 7;

/// Priority gain per tick, 10,000 / millimeters, from 0.1 m up. From Ryzom's
/// frontend (Olivier Cado, 2002).
float Growth(float distance);

struct Tally {
  std::size_t whole = 0;
  std::size_t moved = 0;
  std::size_t still = 0;
  std::size_t held = 0;
  /// Time spent in Choose().
  std::chrono::nanoseconds choosing{0};
};

struct Chosen {
  /// Storage for the pieces that are unit lists.
  std::vector<std::string> lists;
  std::vector<Piece> pieces;
  /// Delta snapshot. The client keeps the units that aren't listed.
  bool changes = false;
};

/// Delta compression under a bandwidth budget. Selects what one client gets in
/// this tick, combat units first and then by priority. units must be sorted by
/// key. Clients without `changes` also get the ids of the unchanged units.
///
/// ```
///  World ----Serialize(), once per tick----> Units (bytes and Hashes by key)
///    |                                         |
///    +--Views::Fill(), 32 m cells--> UnitsIn(view), 5x5 cells
///                                              |
///                                              v         per client
///  Remembered --Hashes not acked--> Choose(), kBudget
///    ^                                         |
///    |                    pieces + player part v
///    |                         Split(), 1200 bytes each --UDP--> client
///    |                                                             |
///    +--Heard(sent)-- Input.seen, Input.seen_before <-----TCP------+
/// ```
Chosen Choose(Remembered& remembered, std::span<const Serialized* const> units,
              uint32_t you, const Player& player, Origin origin,
              std::size_t budget, bool changes, Tally& tally);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_BUDGET_H_
