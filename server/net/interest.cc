#include "server/net/interest.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <vector>

namespace nanommo {

namespace {

void Gather(const Cells& cells, Cell cell, std::vector<uint32_t>& ids) {
  if (const std::vector<uint32_t>* found = cells.find(cell); found != nullptr) {
    ids.insert(ids.end(), found->begin(), found->end());
  }
}

}  // namespace

Cell CellOf(float x, float z) {
  return {.x = static_cast<int>(std::floor(x / kCellSize)),
          .z = static_cast<int>(std::floor(z / kCellSize))};
}

Cell CellOf(Coordinate x, Coordinate z) {
  // Down, as std::floor goes, where division in C++ goes towards zero.
  const auto down = [](int32_t millimetres) {
    const int32_t cell = millimetres / kCellMillimetres;
    return millimetres % kCellMillimetres < 0 ? cell - 1 : cell;
  };
  return {.x = down(x.millimetres()), .z = down(z.millimetres())};
}

Position MiddleOf(Cell cell) {
  const auto middle = [](int cell) {
    return Coordinate::FromMillimetres(static_cast<int32_t>(std::clamp<int64_t>(
        int64_t{cell} * kCellMillimetres + kCellMillimetres / 2,
        std::numeric_limits<int32_t>::min(),
        std::numeric_limits<int32_t>::max())));
  };
  return {.x = middle(cell.x), .z = middle(cell.z)};
}

bool Near(Cell from, Cell to) {
  return std::abs(from.x - to.x) <= kInterestCells &&
         std::abs(from.z - to.z) <= kInterestCells;
}

void Watched::Fill(const Cells& players) {
  clear();
  for (const auto& [cell, here] : players) {
    for (int dz = -kInterestCells; dz <= kInterestCells; ++dz) {
      for (int dx = -kInterestCells; dx <= kInterestCells; ++dx) {
        (*this)[{.x = cell.x + dx, .z = cell.z + dz}];
      }
    }
  }
}

std::vector<uint32_t> Around(const Cells& cells, Cell cell) {
  std::vector<uint32_t> ids;
  for (int dz = -1; dz <= 1; ++dz) {
    for (int dx = -1; dx <= 1; ++dx) {
      Gather(cells, {.x = cell.x + dx, .z = cell.z + dz}, ids);
    }
  }
  return ids;
}

void Views::Look(const Cells& npcs, const Cells& field) {
  clear();
  for (const auto& [cell, here] : players_) {
    View& view = (*this)[cell];
    view.here = here;
    view.players.clear();
    view.monsters.clear();
    view.npcs.clear();
    for (int dz = -kInterestCells; dz <= kInterestCells; ++dz) {
      for (int dx = -kInterestCells; dx <= kInterestCells; ++dx) {
        const Cell near{.x = cell.x + dx, .z = cell.z + dz};
        Gather(players_, near, view.players);
        Gather(monsters_, near, view.monsters);
        Gather(field, near, view.monsters);
        Gather(npcs, near, view.npcs);
      }
    }
  }
}

}  // namespace nanommo
