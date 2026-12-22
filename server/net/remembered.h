#ifndef NANOMMO_SERVER_NET_REMEMBERED_H_
#define NANOMMO_SERVER_NET_REMEMBERED_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <utility>

#include "absl/container/flat_hash_map.h"

#include "common/protocol/parts.h"
#include "common/terrain/coordinate.h"

namespace nanommo {

/// A unit's piece for a tick, serialized once and shared by the clients.
struct Serialized {
  /// A unit that has its name in it already, such as an NPC.
  Serialized(Piece::Kind kind, Position at, const std::string& bytes);
  Serialized(Piece::Kind kind, Position at, std::string bytes,
             std::string with_name);

  Piece Whole(bool with_name) const;

  Piece::Kind kind = Piece::Kind::kPlayer;
  Position at;
  std::string piece;
  std::size_t hash = 0;
  /// The piece with what rarely changes, such as its name and looks.
  std::string named;
  /// As PackGait has it.
  int32_t gait = 0;
  uint32_t after = 0;
  /// In meters, how far the skill it's using goes out from it, or 0.
  float reach = 0.0f;
};

/// What a client was sent in its last worlds, to leave out what it has.
class Remembered {
 public:
  /// A second's worth. A client further behind gets it whole.
  static constexpr std::size_t kMostWorlds = 20;

  struct Piece {
    std::size_t hash = 0;
    /// The first world of those in a row that had it the same.
    int64_t since = 0;
    int64_t last = 0;
    /// The budget held it back, and the client has an older one.
    bool held = false;
    /// The world it last went in with its name, or 0.
    int64_t named = 0;
    /// Goes up while it waits, faster the nearer it is, as in Ryzom's frontend.
    float priority = 0.0f;
  };

  /// The client has `seen` whole. Room for `size` keeps Note's pieces put.
  void Start(int64_t sent, uint32_t copy, int64_t seen, bool full = false,
             std::size_t size = 0);

  Piece& Note(uint64_t key, std::size_t hash);

  /// Whether the client has it as it is, from `seen` and the worlds since.
  bool Has(const Piece& piece) const {
    return has_ != 0 && piece.since <= has_;
  }

  bool Has(uint64_t key, std::size_t hash) { return Has(Note(key, hash)); }

  /// Once in each full world, and as the unit comes into view.
  bool Due(const Piece& piece) const {
    return piece.named == 0 || piece.named < named_from_;
  }

  void Sent(Piece& piece, bool named);

  /// The client keeps the one it has until this goes whole.
  void Hold(Piece& piece);

 private:
  std::deque<std::pair<int64_t, uint32_t>> worlds_;
  absl::flat_hash_map<uint64_t, Piece> pieces_;
  int64_t sent_ = 0;
  /// The world before in the same copy, or 0.
  int64_t before_ = 0;
  /// The world the client has, if it's remembered and in the same copy, or 0.
  int64_t has_ = 0;
  int64_t named_from_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_REMEMBERED_H_
