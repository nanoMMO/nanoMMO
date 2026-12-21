#ifndef NANOMMO_SERVER_NET_INTEREST_H_
#define NANOMMO_SERVER_NET_INTEREST_H_

#include <algorithm>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <variant>
#include <vector>

#include "absl/log/check.h"

#include "common/terrain/coordinate.h"

namespace nanommo {

/// In meters, like the client's chunks.
constexpr float kCellSize = 32.0f;
constexpr int32_t kCellMillimetres = 32'000;
static_assert(Coordinate(kCellSize).millimetres() == kCellMillimetres);

/// Cells each way, for 64 meters.
constexpr int kInterestCells = 2;

struct Cell {
  int x = 0;
  int z = 0;

  auto operator<=>(const Cell&) const = default;
};

Cell CellOf(float x, float z);

Cell CellOf(Coordinate x, Coordinate z);

/// Which a world sent to a player in the cell counts its units' places from.
Position MiddleOf(Cell cell);

bool Near(Cell from, Cell to);

/// One flat vector over a rectangle of cells, which grows. It goes by x and
/// then z, and clear() keeps the memory for the next tick.
template <typename T>
class CellGrid {
 public:
  class Iterator {
   public:
    Iterator(const CellGrid& grid,
             std::vector<std::size_t>::const_iterator place)
        : grid_(&grid), place_(place) {}

    std::pair<Cell, const T&> operator*() const {
      return {grid_->CellAt(*place_), grid_->values_[*place_]};
    }

    Iterator& operator++() {
      ++place_;
      return *this;
    }

    bool operator==(const Iterator& other) const {
      return place_ == other.place_;
    }

   private:
    const CellGrid* grid_;
    std::vector<std::size_t>::const_iterator place_;
  };

  T& operator[](Cell cell) {
    if (!Covers(cell)) {
      Grow(cell);
    }
    const std::size_t place = PlaceOf(cell);
    if (!used_[place]) {
      used_[place] = true;
      places_.insert(std::ranges::upper_bound(places_, place), place);
      if constexpr (requires(T& value) { value.clear(); }) {
        values_[place].clear();
      }
    }
    return values_[place];
  }

  const T* find(Cell cell) const {
    if (!Covers(cell) || !used_[PlaceOf(cell)]) {
      return nullptr;
    }
    return &values_[PlaceOf(cell)];
  }

  bool contains(Cell cell) const { return find(cell) != nullptr; }

  const T& at(Cell cell) const {
    const T* found = find(cell);
    CHECK(found != nullptr)
        << "cell " << cell.x << ", " << cell.z << " is empty";
    return *found;
  }

  std::size_t size() const { return places_.size(); }
  bool empty() const { return places_.empty(); }

  void clear() {
    for (const std::size_t place : places_) {
      used_[place] = false;
    }
    places_.clear();
  }

  Iterator begin() const { return Iterator(*this, places_.begin()); }
  Iterator end() const { return Iterator(*this, places_.end()); }

 private:
  bool Covers(Cell cell) const {
    return cell.x >= from_.x && cell.x < from_.x + depth_ &&
           cell.z >= from_.z && cell.z < from_.z + width_;
  }

  std::size_t PlaceOf(Cell cell) const {
    return static_cast<std::size_t>((cell.x - from_.x) * width_ + cell.z -
                                    from_.z);
  }

  Cell CellAt(std::size_t place) const {
    const int at = static_cast<int>(place);
    return {.x = from_.x + at / width_, .z = from_.z + at % width_};
  }

  void Grow(Cell cell) {
    Cell from = cell;
    Cell to = cell;
    if (!values_.empty()) {
      from = {.x = std::min(from_.x, cell.x), .z = std::min(from_.z, cell.z)};
      to = {.x = std::max(from_.x + depth_ - 1, cell.x),
            .z = std::max(from_.z + width_ - 1, cell.z)};
    }
    CellGrid grown;
    grown.from_ = from;
    grown.depth_ = to.x - from.x + 1;
    grown.width_ = to.z - from.z + 1;
    grown.values_.resize(static_cast<std::size_t>(grown.depth_) *
                         static_cast<std::size_t>(grown.width_));
    grown.used_.resize(grown.values_.size());
    for (std::size_t place = 0; place < values_.size(); ++place) {
      const std::size_t moved = grown.PlaceOf(CellAt(place));
      grown.values_[moved] = std::move(values_[place]);
      grown.used_[moved] = used_[place];
    }
    for (const std::size_t place : places_) {
      grown.places_.push_back(grown.PlaceOf(CellAt(place)));
    }
    *this = std::move(grown);
  }

  Cell from_;
  int depth_ = 0;
  int width_ = 0;
  std::vector<T> values_;
  std::vector<bool> used_;
  std::vector<std::size_t> places_;
};

class Cells : public CellGrid<std::vector<uint32_t>> {
 public:
  template <typename Units>
  void Fill(const Units& units) {
    clear();
    for (const auto& [id, unit] : units) {
      (*this)[CellOf(unit.x, unit.z)].push_back(id);
    }
  }
};

template <typename Units>
Cells CellsOf(const Units& units) {
  Cells cells;
  cells.Fill(units);
  return cells;
}

/// The cells within kInterestCells of a player. What's outside isn't sent.
class Watched : public CellGrid<std::monostate> {
 public:
  void Fill(const Cells& players);
};

/// Takes in everyone within a cell's width of the cell.
std::vector<uint32_t> Around(const Cells& cells, Cell cell);

struct View {
  std::vector<uint32_t> here;
  std::vector<uint32_t> players;
  std::vector<uint32_t> monsters;
  std::vector<uint32_t> npcs;
};

/// NPCs stand still, and go in once as they spawn.
class Views : public CellGrid<View> {
 public:
  template <typename PlayerUnits, typename MonsterUnits>
  void Fill(const PlayerUnits& players, const MonsterUnits& monsters,
            const Cells& npcs, const Cells& field = {}) {
    players_.Fill(players);
    monsters_.Fill(monsters);
    Look(npcs, field);
  }

 private:
  void Look(const Cells& npcs, const Cells& field);

  Cells players_;
  Cells monsters_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_INTEREST_H_
