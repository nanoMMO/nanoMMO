#ifndef NANOMMO_SERVER_INTEREST_H_
#define NANOMMO_SERVER_INTEREST_H_

#include <compare>
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "server/world.h"

namespace nanommo {

/// In metres, like the client's chunks.
constexpr float kCellSize = 32.0f;

/// Cells each way, so that a player gets everyone within 64 metres.
constexpr int kInterestCells = 2;

struct Cell {
  int x = 0;
  int z = 0;

  auto operator<=>(const Cell&) const = default;
};

Cell CellOf(float x, float z);

/// Whether the players in one cell see what happens in the other: within
/// kInterestCells of it each way, as they get the units there.
bool Near(Cell from, Cell to);

/// The ids of what's in each cell.
using Cells = std::map<Cell, std::vector<uint32_t>>;

template <typename Unit>
Cells CellsOf(const std::map<uint32_t, Unit>& units) {
  Cells cells;
  for (const auto& [id, unit] : units) {
    cells[CellOf(unit.x, unit.z)].push_back(id);
  }
  return cells;
}

/// The cells whose units a player gets, from the cells the players are in:
/// those, and the cells within kInterestCells of them. What's in any other,
/// nobody's sent.
std::set<Cell> Watched(const Cells& players);

/// The ids in the cell and the eight round it: everyone within a cell's
/// width of anywhere in it.
std::vector<uint32_t> Around(const Cells& cells, Cell cell);

/// What the players in a cell get: the players, monsters and NPCs near it.
struct View {
  std::vector<uint32_t> here;
  std::vector<uint32_t> players;
  std::vector<uint32_t> monsters;
  std::vector<uint32_t> npcs;
};

/// Players and monsters move, so they go into their cells each time. NPCs
/// stand still, so the server puts them in theirs once, when they spawn.
/// Campus Martius's field's units go with the monsters, as the clients know
/// them as monsters, from their cells.
std::map<Cell, View> Views(const std::map<uint32_t, Player>& players,
                           const std::map<uint32_t, Monster>& monsters,
                           const Cells& npcs, const Cells& field = {});

}  // namespace nanommo

#endif  // NANOMMO_SERVER_INTEREST_H_
