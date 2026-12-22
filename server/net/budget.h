#ifndef NANOMMO_SERVER_NET_BUDGET_H_
#define NANOMMO_SERVER_NET_BUDGET_H_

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

/// In bytes a tick, two datagrams' worth, which makes 48 KB a second.
constexpr std::size_t kBudget = 2400;

/// At five bytes each at most, this fits in a datagram with the own part.
constexpr int kMostIds = 128;

/// Moved units are in lists this long, which fill up a datagram's end.
constexpr int kMostMoved = 32;

/// About what one that has only moved takes, in bytes.
constexpr std::size_t kMovedSize = 7;

/// 10,000 over the distance in millimeters, from 0.1 m up, as in Ryzom's
/// frontend (Olivier Cado, 2002).
float Growth(float distance);

struct Tally {
  std::size_t whole = 0;
  std::size_t moved = 0;
  std::size_t still = 0;
  std::size_t held = 0;
};

struct Chosen {
  /// Pieces that are lists of units have their bytes here.
  std::vector<std::string> lists;
  std::vector<Piece> pieces;
  /// The client keeps those the pieces leave out.
  bool changes = false;
};

/// What the client lacks of the units, which are in order of their keys. The
/// player's fight goes first, and then what's owed the most, up to the budget.
/// An older client doesn't take `changes`, and gets the ids of the rest.
Chosen Choose(Remembered& remembered, std::span<const Serialized* const> units,
              uint32_t you, const Player& player, Origin origin,
              std::size_t budget, bool changes, Tally& tally);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_BUDGET_H_
