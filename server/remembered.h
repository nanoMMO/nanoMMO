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
/// once, with its hash, which each client's world is checked against, and
/// once more with its name and the rest that go once a second.
struct Serialized {
  /// A piece that has its name in it already.
  explicit Serialized(const std::string& bytes);
  Serialized(std::string bytes, std::string with_name);

  std::string piece;
  std::size_t hash = 0;
  /// The piece with the unit's name, level, most health, and a player's
  /// looks, weapon, guild and faction, or a monster's kind, which the client
  /// keeps between the times they come.
  std::string named;
  /// Where the unit is, in metres, which how soon it goes depends on.
  float x = 0.0f;
  float z = 0.0f;
  /// The player it's fighting, by their id: a monster's prey, or the duel
  /// opponent or enemy at war a player has picked.
  uint32_t after = 0;
  /// While a monster uses a skill, how far its shape goes out from it, in
  /// metres, or 0.
  float reach = 0.0f;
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
///
/// It keeps, too, when each piece last went with its name, and how long it's
/// waited for the budget.
class Remembered {
 public:
  /// The most worlds remembered, a second's at 20 a second: a client that
  /// has none of them gets everything whole.
  static constexpr std::size_t kMostWorlds = 20;

  /// A player's or monster's piece in the last world, as it went to the
  /// client.
  struct Piece {
    std::size_t hash = 0;
    /// The first of the worlds in a row, up to this one, that had it the
    /// same.
    int64_t since = 0;
    /// The last world that had it.
    int64_t last = 0;
    /// The budget held it back, by its id, when the client didn't have it as
    /// it was: the client keeps what it had, so it doesn't have the piece
    /// until it next goes whole.
    bool held = false;
    /// When it last went with its name, or 0.
    int64_t named = 0;
    /// How long it's waited to go whole, by how near it is, as Ryzom's
    /// frontend has it: more each world it waits, none once it's gone.
    float priority = 0.0f;
  };

  /// Starts the world sent at `sent`, in the copy of a land with the id
  /// `copy`, for a client that has the world sent at `seen` whole, or none,
  /// 0. A world sent no later than the last, as when the clock steps back,
  /// starts again from nothing, and goes whole. In a full world, once a
  /// second, each piece's name is due again. It makes room for `size` pieces,
  /// those in view, so that those Note gives stay where they are until the
  /// next world starts.
  void Start(int64_t sent, uint32_t copy, int64_t seen, bool full = false,
             std::size_t size = 0);

  /// The piece with the key in this world, with its hash, which it's been
  /// the same since whenever it was, unless it's changed, wasn't in the last
  /// world, or was held back. Each key once a world.
  Piece& Note(uint64_t key, std::size_t hash);

  /// Whether the client has the piece as it is: it was in the world the
  /// client has, and in every world sent since, the same, whole or by its id
  /// as the client had it.
  bool Has(const Piece& piece) const {
    return has_ != 0 && piece.since <= has_;
  }

  /// Notes the piece, and says whether the client has it as it is.
  bool Has(uint64_t key, std::size_t hash) { return Has(Note(key, hash)); }

  /// Whether the piece's name is due: it hasn't gone with it since the last
  /// full world, or since it came into the client's view.
  bool Due(const Piece& piece) const {
    return piece.named == 0 || piece.named < named_from_;
  }

  /// The piece goes whole, with its name or without: it's waited for nothing
  /// since.
  void Sent(Piece& piece, bool named);

  /// The budget holds the piece back: it goes by its id, and the client keeps
  /// what it has. Unless the client has it as it is, it doesn't have it until
  /// it next goes whole.
  void Hold(Piece& piece);

 private:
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
  /// The last full world: a piece that hasn't gone with its name since is
  /// due.
  int64_t named_from_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_REMEMBERED_H_
