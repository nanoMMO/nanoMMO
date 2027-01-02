#ifndef NANOMMO_COMMON_TERRAIN_PATHS_H_
#define NANOMMO_COMMON_TERRAIN_PATHS_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "common/terrain/coordinate.h"
#include "common/terrain/ground.h"
#include "common/terrain/lands.h"
#include "common/terrain/storey_paths.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Ground that a path goes round where it can, at kShunned times the cost.
struct Shunned {
  Place middle;
  /// Meters.
  float reach = 0.0f;
};

/// A* over a grid of 1 m squares, https://algs4.cs.princeton.edu/44sp/.
///
/// ```
///   F . . . . .      F from, T to, # blocked
///   . o . # . .      o square of the path, * corner that Straighten() keeps
///   . . o # . .
///   . . o # . .      cost      1 straight, sqrt(2) diagonal
///   . . * o o T      estimate  octile distance to T
///                    water     kSwimCost times as much, for swimmers
/// ```
///
/// On a land with storeys, Route() joins such a path on the ground with those
/// of StoreyPaths on the floors. The ways in of a site are linked by the
/// floors, which leads a path over a bridge. Joined tiles have one grid, and
/// their seams are open where a body gets over them.
///
/// ```
///   ground squares          site of a bridge          ground squares
///   F o o o o o way in ==== StoreyPaths ==== way in o o o o T
///               (Link, the length is the cost)
/// ```
class Paths {
 public:
  /// Side of a square in meters.
  static constexpr float kSquare = 1.0f;

  /// Limit of expanded squares per search, under a sixth of an island.
  static constexpr int kMostSearched = 40000;

  static constexpr float kShunned = 8.0f;

  /// Cost of a meter of water. A path swims where the way on land is longer by
  /// more than that.
  static constexpr float kSwimCost = 3.0f;

  /// kYes also crosses water, except where the current is. Lava is crossed on
  /// the way out alone.
  enum class Swims { kNo, kYes };

  explicit Paths(const WorldGround& ground);

  /// Corners of the path without `from`, up to the closest square if `to` is
  /// out of reach. Either can be in a gap too narrow for a square. Empty if
  /// the ground by `to` is blocked.
  std::vector<Place> Find(Place from, Place to, Swims swims = Swims::kNo,
                          std::span<const Shunned> shunned = {});

  /// Line of sight over open squares, outside of the shunned ground.
  bool Clear(Place from, Place to, std::span<const Shunned> shunned = {}) const;

  bool Open(Place place) const;
  /// `place`, or the middle of the closest open square next to it.
  Place OpenBy(Place place) const;

  /// Whether a path can swim there.
  bool Wet(Place place) const;

  /// Find(), Clear() and Open() for positions with a storey. A long route to
  /// another tile goes along the roads over the necks.
  ///
  /// ```
  ///   from o . . o crossing_[0] . . o crossing_[1] . . o to     a search each
  ///   ----------- seam ------------ seam -----------
  /// ```
  std::vector<Position> Route(const WorldGround& ground, Position from,
                              Position to, Swims swims = Swims::kNo,
                              std::span<const Shunned> shunned = {});
  bool Straight(const WorldGround& ground, Position from, Position to) const;
  bool Stands(const WorldGround& ground, Position at) const;

  int searched() const { return searched_; }

 private:
  /// Path between two ways in of a site.
  struct Link {
    int from = 0;
    int to = 0;
    Place start;
    float length = 0.0f;
    std::vector<Position> way;
  };
  /// Position on the ground where a search starts or ends, and the path between
  /// it and a position on a floor.
  struct End {
    Place at;
    int square = -1;
    float length = 0.0f;
    std::vector<Position> way;
  };

  /// Route() with one search. Sets arrived_.
  std::vector<Position> Leg(const WorldGround& ground, Position from,
                            Position to, Swims swims,
                            std::span<const Shunned> shunned);
  /// Adds the sites of a tile, with the paths between their ways in.
  void LinkSites(const Terrain& terrain, std::size_t tile);
  /// Row-major index, or -1 outside the ground.
  int SquareOf(Place place) const;
  Place Middle(int square) const;
  float Estimate(int square, int goal) const;
  /// Estimate() of the closest end, with the length left from there.
  float Estimate(int square, const std::vector<End>& goals) const;
  /// Find() from the closest of several starts to the closest of several goals.
  /// Sets arrived_.
  std::vector<Position> Search(std::vector<End> starts, std::vector<End> goals,
                               const std::vector<Link>& links, Swims swims,
                               std::span<const Shunned> shunned);
  /// Calls visit(next, cost) for the squares that a step from this one leads
  /// to.
  template <typename Visit>
  void EachNext(int square, bool swum, std::span<const Shunned> shunned,
                const Visit& visit) const;
  /// From the start of the last search to a square that it reached.
  std::vector<int> SquaresTo(int square) const;
  /// The corners of a path over the squares and the links between them. `goal`
  /// is null where the path ends short of one.
  std::vector<Position> WayOver(const std::vector<int>& squares,
                                const End& start, const End* goal,
                                const std::vector<Link>& links,
                                std::span<const Shunned> shunned) const;
  /// `at` on the ground and the ways in of the sites that lead to it.
  std::vector<End> EndsOf(const WorldGround& ground, Position at, bool leaving);
  /// Whether a path over the ground can end at `at`.
  bool EndsAt(const WorldGround& ground, Position at) const;
  /// Whether a straight walk starts or ends in a gap, which Clear() can't see
  /// into.
  bool StraightByAGap(const WorldGround& ground, Position from, Position to,
                      std::span<const Shunned> shunned) const;
  /// Clear() over water too.
  bool ClearAfloat(Place from, Place to) const;
  /// String pulling. Drops the squares between two that see each other, within
  /// a stretch of land or water.
  std::vector<Place> Straighten(Place from, const std::vector<Place>& squares,
                                std::span<const Shunned> shunned) const;
  /// Steps from a gap too narrow for a square to the middle of an open square.
  /// Empty if none is near.
  std::vector<Place> OutOf(Place from) const;
  /// Moves a goal in such a gap out to the open square, with the steps back as
  /// the way.
  void LeadInto(End& goal) const;
  Place Point(int point) const;
  bool Burns(int square) const { return lava_[square / across_]; }

  /// Squares to a row, and rows.
  int across_ = 0;
  int down_ = 0;
  /// Northwest corner of the grid.
  Place corner_;
  std::vector<bool> open_;
  /// Squares that aren't open_ and can be swum.
  std::vector<bool> water_;
  /// By row, whether the liquid is lava.
  std::vector<bool> lava_;
  /// Walkable points half a square apart, points_across_ to a row.
  int points_across_ = 0;
  int points_down_ = 0;
  std::vector<bool> walkable_;
  // Entries are valid if stamp_ equals search_, which saves clearing them.
  std::vector<float> cost_;
  std::vector<int> came_from_;
  std::vector<uint32_t> stamp_;
  uint32_t search_ = 0;
  int searched_ = 0;
  bool arrived_ = false;
  // By site.
  std::vector<StoreyPaths> storeys_;
  /// Index into the tiles of the ground.
  std::vector<std::size_t> tile_of_;
  /// The ways in of each site, or a place by them on an open square.
  std::vector<std::vector<Place>> gates_;
  std::vector<Link> links_;
  /// Where the roads go over the seams, from north to south.
  std::vector<Place> crossings_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_PATHS_H_
