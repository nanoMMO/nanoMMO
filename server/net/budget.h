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
#include "server/net/serialized.h"
#include "server/world/world.h"

namespace nanommo {

/// In bytes a tick, two datagrams' worth, which makes 48 KB a second.
constexpr std::size_t kBudget = 2400;

/// At five bytes each at most, this fits in a datagram with the own part.
constexpr int kMostIds = 128;

/// What the place of one held back takes, in ids and about in bytes.
constexpr int kPlaceIds = 2;
constexpr std::size_t kPlaceSize = 6;

/// 10,000 over the distance in millimeters, from 0.1 m up, as in Ryzom's
/// frontend (Olivier Cado, 2002).
float Growth(float distance);

struct Tally {
  std::size_t whole = 0;
  std::size_t still = 0;
  std::size_t held = 0;
};

/// The player's fight goes whole first, and then what's owed the most, up to
/// the budget. The rest go by their ids, with their places for a quarter of it.
std::vector<Piece> Choose(
    Remembered& remembered, const View& view, uint32_t you,
    const Player& player,
    const absl::flat_hash_map<uint32_t, Serialized>& players,
    const absl::flat_hash_map<uint32_t, Serialized>& monsters, Origin origin,
    std::size_t budget, std::vector<std::string>& ids, Tally& tally);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_BUDGET_H_
