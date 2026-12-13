#ifndef NANOMMO_COMMON_TERRAIN_PATHS_H_
#define NANOMMO_COMMON_TERRAIN_PATHS_H_

#include <cstdint>
#include <vector>

#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The walkable metre squares of a land and A* shortest ways over them.
/// Searches run between ticks on walk requests, capped at kMostSearched
/// squares, after which the way goes as near as it got.
class Paths {
 public:
  /// In metres along each side.
  static constexpr float kSquare = 1.0f;

  /// A little under a sixth of the island's squares.
  static constexpr int kMostSearched = 40000;

  explicit Paths(const Terrain& terrain);

  /// The way from `from` to `to` as places to walk to straight, ending at `to`
  /// or the nearest place the search reached. Empty when there's no way, as
  /// when a player can't stand at `to` or `from` is off the land.
  std::vector<Place> Find(Place from, Place to);

  /// Whether a straight walk from one place to the other stays on squares a
  /// player can walk on.
  bool Clear(Place from, Place to) const;

  /// Whether the square the place is in is one a player can walk on.
  bool Open(Place place) const;

  /// How many squares the last search looked at.
  int searched() const { return searched_; }

 private:
  /// The square the place is in, by its index, or -1 off the land.
  int SquareOf(Place place) const;
  Place Middle(int square) const;
  /// Along the shortest way there could be, around nothing.
  float Estimate(int square, int goal) const;
  /// The squares, as places, cut down to the places where the way turns, so
  /// that each is in sight of the one before.
  std::vector<Place> Straighten(Place from,
                                const std::vector<Place>& squares) const;

  int size_ = 0;
  float half_ = 0.0f;
  std::vector<bool> open_;
  // Search state kept between searches, which saves clearing or allocating a
  // quarter of a million of each. A square's cost and origin count while its
  // stamp equals the current search number.
  std::vector<float> cost_;
  std::vector<int> came_from_;
  std::vector<uint32_t> stamp_;
  uint32_t search_ = 0;
  int searched_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_PATHS_H_
