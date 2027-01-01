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
constexpr std::size_t kMostIds = 128;

/// Units per list of moves, small enough to fill the end of a datagram.
constexpr std::size_t kMostMoved = 32;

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
/// this tick, combat units first and then by priority.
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
///
/// The work is on arrays with an entry for each unit in view, in the order of
/// their keys. Each loop over them is short and writes to one array, which
/// compilers turn into vector instructions. A server in a crowd goes through a
/// million pairs of a client and a unit per tick.
class Chooser {
 public:
  /// The fields of World for a list of players and one of monsters.
  struct ListFields {
    uint32_t players = 0;
    uint32_t monsters = 0;
  };

  /// Clients without `changes` also get the ids of the unchanged units.
  Chosen Choose(Remembered& remembered, const InView& view, uint32_t you,
                const Player& player, Origin origin, std::size_t budget,
                bool changes, Tally& tally);

 private:
  void FindFight(const InView& view, uint32_t you, const Player& player);
  void FindOwed(const InView& view, uint32_t you, const Remembered& remembered,
                const Remembered::Units& known, bool changes);
  /// Decides which of the owed units go.
  void Fit(std::size_t budget);
  /// Lets that many position updates go, and returns how many there were.
  std::size_t FitPlaces(std::size_t room);
  /// Lets whole pieces go until the bytes are spent. The last one may exceed
  /// them, or a large one would starve.
  void FitWholes(std::size_t room);
  std::size_t BytesOf(std::span<const Mask> wholes) const;
  /// Lists the units that are late, and for a client without a world to change
  /// those that it has as they are.
  void ListOthers(const InView& view, uint32_t you,
                  const Remembered::Units& known, Chosen& chosen);
  /// Lists the units in scratch_.
  void List(ListFields fields, const InView& view,
            std::vector<std::string>& lists);

  /// The arrays are kept for the next client, which saves allocating them.
  std::vector<float> distances_;
  std::vector<float> growth_;
  /// Units sent regardless of the budget, which are the player, targets,
  /// attackers and monsters whose skill can reach the player.
  std::vector<Mask> fight_;
  /// Units that the client lacks the name of.
  std::vector<Mask> name_;
  /// Units owed as a whole piece, and those that a position update would do
  /// for. One in both goes whole if there is room.
  std::vector<Mask> whole_;
  std::vector<Mask> place_;
  /// Priorities of those that wait for the budget, or 0.
  std::vector<float> whole_queue_;
  std::vector<float> place_queue_;
  /// Approximate bytes as a whole piece.
  std::vector<uint32_t> sizes_;
  /// Units that go, whole or as a position update, and those held back.
  std::vector<Mask> goes_whole_;
  std::vector<Mask> moved_;
  std::vector<Mask> late_;
  /// For intermediate results.
  std::vector<Mask> scratch_;
  std::vector<uint32_t> indices_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_BUDGET_H_
