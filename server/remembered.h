#ifndef NANOMMO_SERVER_REMEMBERED_H_
#define NANOMMO_SERVER_REMEMBERED_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>

#include "absl/container/flat_hash_map.h"

namespace nanommo {

/// A player's or monster's piece of the worlds sent in a tick, serialized
/// once, with its hash, which each client's world is checked against.
struct Serialized {
  explicit Serialized(std::string bytes);

  std::string piece;
  std::size_t hash = 0;
};

/// What the server remembers of the worlds it sent one client, to leave out
/// of the next what the client has as it is: when each of its last worlds was
/// sent, and in which copy of a land, and for each player's and monster's
/// piece in the last of them, its hash, and since which world it's been in
/// each, the same.
///
/// Whether the client has a piece is one lookup, however many worlds it's
/// behind: the piece is the same in each world since the one it has if it's
/// been the same since before then.
class Remembered {
 public:
  /// The most worlds remembered, a second's at 20 a second: a client that
  /// has none of them gets everything whole.
  static constexpr std::size_t kMostWorlds = 20;

  /// Starts the world sent at `sent`, in the copy of a land with the id
  /// `copy`, for a client that has the world sent at `seen` whole, or none,
  /// 0. A world sent no later than the last, as when the clock steps back,
  /// starts again from nothing, and goes whole.
  void Start(int64_t sent, uint32_t copy, int64_t seen);

  /// Whether the client has the piece with the key as it is, by its hash:
  /// it was in the world the client has, and in every world sent since, the
  /// same. Either way, this world has it. Each key once a world.
  bool Has(uint64_t key, std::size_t hash);

 private:
  struct Piece {
    std::size_t hash = 0;
    /// The first of the worlds in a row, up to this one, that had it the
    /// same.
    int64_t since = 0;
    /// The last world that had it.
    int64_t last = 0;
  };

  /// When each world was sent, oldest first, and its copy's id.
  std::deque<std::pair<int64_t, uint32_t>> worlds_;
  /// The pieces of the last world, by their keys.
  absl::flat_hash_map<uint64_t, Piece> pieces_;
  int64_t sent_ = 0;
  /// The world before this one, if it was in the same copy, or 0: a piece
  /// that was in it can go on being the same.
  int64_t before_ = 0;
  /// The world the client has, if it's remembered and in the same copy, or
  /// 0.
  int64_t has_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_REMEMBERED_H_
