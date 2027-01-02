#ifndef NANOMMO_COMMON_TERRAIN_STOREY_PATHS_H_
#define NANOMMO_COMMON_TERRAIN_STOREY_PATHS_H_

#include <array>
#include <cstdint>
#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/ground.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A* over the floors and stairs of a site of Storeys and the ground around it.
/// The graph is built once from the walkable squares of each storey. The ground
/// is left out if the site has no way in.
class StoreyPaths {
 public:
  /// Side of a square in meters.
  static constexpr float kSquare = 0.5f;

  /// `site` is an index into the sites of the terrain's storeys().
  StoreyPaths(const Terrain& terrain, int site);

  /// Whether the site covers the position.
  bool Has(Position at) const {
    return bounds_.Has(at.x.metres(), at.z.metres());
  }

  /// As Paths::Find().
  std::vector<Position> Find(const Terrain& terrain, Position from,
                             Position to);

  /// Length of the last path along the squares, in meters.
  float length() const { return length_; }

  /// Whether the last path reaches `to`.
  bool arrived() const { return arrived_; }

  int searched() const { return searched_; }

  /// Number of walkable squares.
  int squares() const { return static_cast<int>(spots_.size()); }

 private:
  struct Spot {
    Position at;
    float height = 0.0f;
  };
  /// Grid of one storey. x0 and z0 are the corner from the lattice's middle,
  /// along the rows and across them.
  struct Layer {
    int storey = 0;
    float x0 = 0.0f;
    float z0 = 0.0f;
    int across = 0;
    int down = 0;
    /// Index into spots_, or -1.
    std::vector<int32_t> spots;
  };

  int SpotIn(int storey, float x, float z) const;
  /// Closest spot in a straight line, or -1.
  int SpotNear(const Terrain& terrain, Position at) const;
  float Estimate(int spot, int goal) const;

  Storeys::Bounds bounds_;
  /// At 0, 0 without a lattice in the plan.
  Lattice lattice_;
  std::vector<Layer> layers_;
  std::vector<Spot> spots_;
  // Neighbor by spot and direction (kWays), or -1.
  std::vector<std::array<int32_t, 8>> steps_;
  // Entries are valid if stamp_ equals search_, which saves clearing them.
  std::vector<float> cost_;
  std::vector<int32_t> came_from_;
  std::vector<uint32_t> stamp_;
  uint32_t search_ = 0;
  int searched_ = 0;
  float length_ = 0.0f;
  bool arrived_ = false;
};

/// Whether a straight walk ends on the storey of `to`.
bool StraightWalk(const WorldGround& ground, Position from, Position to);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_STOREY_PATHS_H_
