#ifndef NANOMMO_COMMON_TERRAIN_STOREY_PATHS_H_
#define NANOMMO_COMMON_TERRAIN_STOREY_PATHS_H_

#include <array>
#include <cstdint>
#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A* over a castle's floors and the ground round it, up and down its stairs.
class StoreyPaths {
 public:
  /// In meters along each side.
  static constexpr float kSquare = 0.5f;

  /// For a land with storeys.
  explicit StoreyPaths(const Terrain& terrain);

  /// The places where the way turns, up to as near `to` as it got, or empty.
  std::vector<Position> Find(const Terrain& terrain, Position from,
                             Position to);

  /// The last way's length in meters, from one square to the next.
  float length() const { return length_; }

  /// Whether the last way got to where it was going.
  bool arrived() const { return arrived_; }

  int searched() const { return searched_; }

  /// The squares a player can stand on.
  int squares() const { return static_cast<int>(spots_.size()); }

 private:
  struct Spot {
    Position at;
    float height = 0.0f;
  };
  /// A storey's squares.
  struct Layer {
    int storey = 0;
    float x0 = 0.0f;
    float z0 = 0.0f;
    int across = 0;
    int down = 0;
    /// The square's spot, or -1.
    std::vector<int32_t> spots;
  };

  int SpotIn(int storey, float x, float z) const;
  /// The one nearest that a straight walk leads to, or -1.
  int SpotNear(const Terrain& terrain, Position at) const;
  float Estimate(int spot, int goal) const;

  std::vector<Layer> layers_;
  std::vector<Spot> spots_;
  // By spot, where a step in each of eight ways leads, or -1.
  std::vector<std::array<int32_t, 8>> steps_;
  // An entry counts while its stamp is the current search.
  std::vector<float> cost_;
  std::vector<int32_t> came_from_;
  std::vector<uint32_t> stamp_;
  uint32_t search_ = 0;
  int searched_ = 0;
  float length_ = 0.0f;
  bool arrived_ = false;
};

/// Whether steps straight from one place to the other end on its storey.
bool StraightWalk(const Terrain& terrain, Position from, Position to);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_STOREY_PATHS_H_
