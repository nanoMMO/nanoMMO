#ifndef NANOMMO_COMMON_TERRAIN_SKY_ISLANDS_H_
#define NANOMMO_COMMON_TERRAIN_SKY_ISLANDS_H_

#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Stream on top of a floating island, from a spring to the edge.
struct SkyStream {
  int island = 0;
  /// Surface height of the water.
  float level = 0.0f;
  float width = 0.0f;
  /// Radius of the pool at the spring.
  float pool = 0.0f;
  /// From the spring to a point past the edge.
  std::vector<Place> route;
  /// Where the route crosses the edge.
  Place lip;
  /// Direction of the fall. Turns, clockwise from north.
  float facing = 0.0f;
  /// Where the fall comes down after some 50 m.
  LocalPlace foot;
};

/// Radius of the pool under a fall that is `width` wide at its lip, clear of
/// its foot.
constexpr float PoolUnder(float width) { return 0.75f * width + 0.9f; }

/// Tapered rock below a floating island. Its tip is `length` below
/// SkyIsland::height.
struct SkySpur {
  Place at;
  float radius = 0.0f;
  float length = 0.0f;
};

/// Floating islands of a land. Independent of the world's seed. Identical on
/// server and clients. The islands don't overlap in plan, which makes their
/// tops one height field:
///
///   Top ______/\__,---.___      ground()
///       \   |        |   /      Depth()
///        \_/ \   /\_/ \_/
///  Underside   \/
class SkyIslands {
 public:
  /// Storey of the tops, in PlansOf(). Bridges have the one below.
  static constexpr int kStorey = 2;

  /// Over a land with its (0, 0) at `middle` in the world, where all the
  /// places are but those of the shape.
  explicit SkyIslands(const IslandShape& shape, Place middle = {});

  const std::vector<SkyIsland>& islands() const { return islands_; }
  const std::vector<SkyStream>& streams() const { return streams_; }

  /// The tops, with their trees and rocks, on the grid of the land. Heights
  /// past the edges have no meaning. See Terrain::HasGround().
  const Terrain& ground() const { return *ground_; }

  /// Index into islands(), or -1 past the edges.
  int At(float x, float z) const;

  /// nullopt past the edges.
  std::optional<float> Top(float x, float z) const;
  std::optional<float> Underside(float x, float z) const;

  /// True for ground without a trunk or a boulder.
  bool Walkable(float x, float z) const { return ground_->Walkable(x, z); }

  /// Meters from the edge of an island along the ray from its center. Negative
  /// inside.
  float Out(int island, float x, float z) const;

  /// Thickness below SkyIsland::height, for points inside the edge.
  float Depth(int island, float x, float z) const;

  /// The first is the longest.
  const std::vector<SkySpur>& spurs(int island) const { return spurs_[island]; }

  /// Bounds of the tops of all islands.
  float lowest() const { return lowest_; }
  float highest() const { return highest_; }

 private:
  float TopAt(int island, float x, float z, float out) const;
  SkyStream StreamOf(int island, const SkyIsland::Fall& fall) const;
  std::vector<SkySpur> SpursOf(int island) const;

  std::vector<SkyIsland> islands_;
  std::vector<SkyStream> streams_;
  std::vector<std::vector<SkySpur>> spurs_;
  std::unique_ptr<const Terrain> ground_;
  float lowest_ = 0.0f;
  float highest_ = 0.0f;
};

/// Floors of the tops with their trunks and boulders, and the rock below them,
/// a plan for each island. No way in leads there from the ground. `land` has
/// the heights of the trees.
std::vector<StoreyPlan> PlansOf(const SkyIslands& sky, const Terrain& land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_SKY_ISLANDS_H_
