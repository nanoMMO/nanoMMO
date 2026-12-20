#include "server/net/budget.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "tracy/Tracy.hpp"

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

namespace {

// A piece the client doesn't have as it is, or whose name is due, waiting
// its turn.
struct Owed {
  Remembered::Piece* piece = nullptr;
  Piece whole;
  std::size_t size = 0;
  bool named = false;
  uint32_t id = 0;
  bool monster = false;
};

// Whether the unit goes whatever the budget: the player's own, what they've
// picked, whoever's fighting them, and a monster whose skill under way could
// land on them, so that they see it in time to step out.
bool InTheFight(uint32_t you, const Player& player, uint32_t id, bool monster,
                const Serialized& unit, float distance) {
  if (monster) {
    return id == player.target || unit.after == you ||
           (unit.reach > 0.0f && distance <= unit.reach);
  }
  return id == you || id == player.target_player || unit.after == you;
}

}  // namespace

float Growth(float distance) {
  return 10000.0f / std::max(distance * 1000.0f, 100.0f);
}

std::vector<Piece> Choose(
    Remembered& remembered, const View& view, uint32_t you,
    const Player& player,
    const absl::flat_hash_map<uint32_t, Serialized>& players,
    const absl::flat_hash_map<uint32_t, Serialized>& monsters, Origin origin,
    std::size_t budget, std::vector<std::string>& ids, Tally& tally) {
  std::vector<Piece> whole;
  whole.reserve(view.players.size() + view.monsters.size());
  std::vector<Owed> owed;
  owed.reserve(view.players.size() + view.monsters.size());
  // The ids go in pieces of their own, kMostIds to a piece.
  std::vector<protocol::World> by_id;
  int in_last = kMostIds;
  const auto by_id_piece = [&by_id, &in_last]() -> protocol::World& {
    if (in_last == kMostIds) {
      by_id.emplace_back();
      in_last = 0;
    }
    ++in_last;
    return by_id.back();
  };
  std::size_t spent = 0;
  const auto look = [&](uint32_t id, bool monster) {
    const Serialized& unit = monster ? monsters.at(id) : players.at(id);
    // A monster's id goes above a player's, as the two count apart.
    Remembered::Piece& piece =
        remembered.Note(monster ? uint64_t{1} << 32 | id : id, unit.hash);
    const bool due = remembered.Due(piece);
    if (remembered.Has(piece) && !due) {
      // The client has it as it is, so it's owed nothing.
      piece.priority = 0.0f;
      ++tally.still;
      if (monster) {
        by_id_piece().add_still_monsters(id);
      } else {
        by_id_piece().add_still_players(id);
      }
      return;
    }
    const Piece sent = unit.Whole(due);
    const std::size_t size = SizeOf(sent, origin);
    const float dx = unit.at.x - player.x;
    const float dz = unit.at.z - player.z;
    const float distance = std::sqrt(dx * dx + dz * dz);
    if (InTheFight(you, player, id, monster, unit, distance)) {
      whole.push_back(sent);
      spent += size;
      remembered.Sent(piece, due);
      return;
    }
    piece.priority += Growth(distance);
    owed.push_back({.piece = &piece,
                    .whole = sent,
                    .size = size,
                    .named = due,
                    .id = id,
                    .monster = monster});
  };
  for (const uint32_t id : view.players) {
    look(id, false);
  }
  for (const uint32_t id : view.monsters) {
    look(id, true);
  }

  // Unless they all fit, the most owed go first, until the budget's spent:
  // the last of them goes over it, as Ryzom's frontend lets it, so that no
  // piece is too big to ever go. The first `held` of owed are left.
  std::size_t owing = 0;
  for (const Owed& each : owed) {
    owing += each.size;
  }
  std::size_t held = 0;
  if (spent + owing > budget) {
    ZoneScopedN("budget");
    const auto less_owed = [](const Owed& a, const Owed& b) {
      return a.piece->priority < b.piece->priority;
    };
    std::ranges::make_heap(owed, less_owed);
    held = owed.size();
    while (held > 0 && spent < budget) {
      std::ranges::pop_heap(owed.begin(),
                            owed.begin() + static_cast<std::ptrdiff_t>(held),
                            less_owed);
      --held;
      spent += owed[held].size;
    }
  }
  for (std::size_t i = held; i < owed.size(); ++i) {
    whole.push_back(owed[i].whole);
    remembered.Sent(*owed[i].piece, owed[i].named);
  }
  // What's held back goes by its id, and the client keeps what it has. If
  // it has the piece as it is, only its name waits, and it's still.
  for (std::size_t i = 0; i < held; ++i) {
    const Owed& each = owed[i];
    const bool had = remembered.Has(*each.piece);
    remembered.Hold(*each.piece);
    protocol::World& piece = by_id_piece();
    if (had) {
      ++tally.still;
      if (each.monster) {
        piece.add_still_monsters(each.id);
      } else {
        piece.add_still_players(each.id);
      }
    } else {
      ++tally.held;
      if (each.monster) {
        piece.add_held_monsters(each.id);
      } else {
        piece.add_held_players(each.id);
      }
    }
  }
  tally.whole += whole.size();

  ids.clear();
  ids.reserve(by_id.size());
  for (const protocol::World& piece : by_id) {
    ids.push_back(piece.SerializeAsString());
  }
  std::vector<Piece> pieces;
  pieces.reserve(ids.size() + whole.size());
  for (const std::string& piece : ids) {
    pieces.push_back({.bytes = piece});
  }
  pieces.insert(pieces.end(), whole.begin(), whole.end());
  return pieces;
}

}  // namespace nanommo
