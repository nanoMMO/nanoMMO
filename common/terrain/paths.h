#ifndef NANOMMO_COMMON_TERRAIN_PATHS_H_
#define NANOMMO_COMMON_TERRAIN_PATHS_H_

#include <cstdint>
#include <memory>
#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "common/terrain/storey_paths.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A* over the walkable squares of a land, which is Dijkstra's algorithm with
/// an estimate of the way left, https://algs4.cs.princeton.edu/44sp/.
class Paths {
 public:
  /// In meters along each side.
  static constexpr float kSquare = 1.0f;

  /// A little under a sixth of the island's squares.
  static constexpr int kMostSearched = 40000;

  explicit Paths(const Terrain& terrain);

  /// The places where the way turns, up to as near `to` as it got, or empty.
  std::vector<Place> Find(Place from, Place to);

  /// Whether a straight walk stays on open squares.
  bool Clear(Place from, Place to) const;

  bool Open(Place place) const;

  /// As Find, Clear and Open, on all the storeys of the land.
  std::vector<Position> Route(const Terrain& terrain, Position from,
                              Position to);
  bool Straight(const Terrain& terrain, Position from, Position to) const;
  bool Stands(const Terrain& terrain, Position at) const;

  int searched() const { return searched_; }

 private:
  /// The square's index, or -1 off the land.
  int SquareOf(Place place) const;
  Place Middle(int square) const;
  float Estimate(int square, int goal) const;
  /// Cuts the squares down to the places where the way turns.
  std::vector<Place> Straighten(Place from,
                                const std::vector<Place>& squares) const;

  int size_ = 0;
  float half_ = 0.0f;
  std::vector<bool> open_;
  // An entry counts while its stamp is the current search.
  std::vector<float> cost_;
  std::vector<int> came_from_;
  std::vector<uint32_t> stamp_;
  uint32_t search_ = 0;
  int searched_ = 0;
  /// None in a land with the ground alone.
  std::unique_ptr<StoreyPaths> storeys_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_PATHS_H_
