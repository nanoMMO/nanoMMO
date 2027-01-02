#ifndef NANOMMO_COMMON_TERRAIN_STOREYS_H_
#define NANOMMO_COMMON_TERRAIN_STOREYS_H_

#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

#include "common/terrain/box_grid.h"
#include "common/terrain/height_field.h"

namespace nanommo {

/// Angle in turns, [0, 1). 0 is east, 0.25 south. The same on all machines.
float TurnOf(float x, float z);

/// Walkable surface of a storey, a rectangle, a ring sector, an outline or a
/// height field. Meters.
struct Floor {
  enum class Rise { kNone, kEast, kSouth, kTurn, kAlong };

  int storey = 0;
  bool round = false;
  float x0 = 0.0f;
  float z0 = 0.0f;
  float x1 = 0.0f;
  float z1 = 0.0f;
  float middle_x = 0.0f;
  float middle_z = 0.0f;
  float inner = 0.0f;
  float outer = 0.0f;
  /// Turns, as in TurnOf().
  float from = 0.0f;
  float sweep = 1.0f;
  /// Meters above the sea at the start and the end of the rise.
  float low = 0.0f;
  float high = 0.0f;
  Rise rise = Rise::kNone;
  /// Removes the storey's earlier floors, or the ground on storey 0.
  bool hole = false;
  /// Leaves a hole in the ground open to swimmers, as under a bridge.
  bool spans = false;
  /// Corners of a polygon in order, which replaces the rectangle.
  std::vector<std::array<float, 2>> outline;
  /// Rise::kAlong. Evenly spaced from (x0, z0) to (x1, z1), linear in between
  /// and constant across. Two are a slope in any direction, more an arch.
  std::vector<float> profile;
  /// Replaces the shape and the rise. Shared by copies of the plan.
  std::shared_ptr<const HeightField> field;

  bool Has(float x, float z) const;
  float Height(float x, float z) const;
};

/// Collider, a box or a ring sector, from `low` to `high`.
struct Obstacle {
  bool round = false;
  float x = 0.0f;
  float z = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float inner = 0.0f;
  float outer = 0.0f;
  /// Ring sector in turns.
  float from = 0.0f;
  float sweep = 1.0f;
  float low = 0.0f;
  float high = 0.0f;
  /// Doorways don't cut through it, as with a table.
  bool whole = false;
  /// Doesn't block sight, attacks or the camera, as with a rail.
  bool open = false;
  /// Whether a body can stand on the top. It slides off others.
  bool carries = true;
  /// Unit vector of a box's x axis.
  std::array<float, 2> along = {1.0f, 0.0f};

  /// Horizontal distance in meters, 0 inside.
  float Away(float at_x, float at_z) const;
};

/// Opening in the walls it overlaps.
struct Doorway {
  float x = 0.0f;
  float z = 0.0f;
  /// Direction of passage, x or z.
  bool along_x = false;
  float half = 0.0f;
  /// Half the depth, along the direction of passage.
  float reach = 0.0f;
  float sill = 0.0f;
  float top = 0.0f;
  /// Shut until Storeys::Opened() with this many stages. 0 for an open one.
  int after = 0;
};

/// Roof surface, which Clear() treats as solid.
struct Cover {
  enum class Kind { kFlat, kGableX, kGableZ, kHipped, kCone };

  Kind kind = Kind::kFlat;
  /// For a cone, half_x and half_z are both the radius.
  float x = 0.0f;
  float z = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float eaves = 0.0f;
  float ridge = 0.0f;
  /// Unit vector of the roof's x axis.
  std::array<float, 2> along = {1.0f, 0.0f};

  std::optional<float> Height(float at_x, float at_z) const;

  /// Unit vector down the slope, or away from the middle where it's level.
  std::pair<float, float> Down(float at_x, float at_z) const;
};

/// Squares of StoreyPaths, with the middle of one of them at x, z.
struct Lattice {
  float x = 0.0f;
  float z = 0.0f;
  /// Unit vector of the rows.
  std::array<float, 2> along = {1.0f, 0.0f};
};

/// One structure, such as a castle or a bridge.
struct StoreyPlan {
  std::vector<Floor> floors;
  std::vector<Obstacle> solids;
  std::vector<Doorway> doorways;
  std::vector<Cover> covers;
  /// Entrances at ground level, used by Paths::Route(). Paths also cross a
  /// structure with several. Empty if the ground doesn't lead to the floors.
  std::vector<std::array<float, 2>> ways_in;
  /// For paths through a narrow door at an angle. Along x and z without it.
  std::optional<Lattice> lattice;
  /// The client cuts it open around a player inside. The walls and roof don't
  /// stop the camera.
  bool cutaway = false;
};

/// Moves all of a plan's places by meters.
void Move(StoreyPlan& plan, float x, float z);

/// Levels of the soles that a body in the air can have at a place. Meters above
/// the sea.
///
/// ```
///   over   - - -   the head touches a ceiling
///            o
///   level   /|\   anywhere
///           / \   in between
///   under  =====   top of a crate or a tree, else rest
///   rest   _____   floor of the storey, or the depth of a floating body
/// ```
struct Room {
  int storey = 0;
  float rest = 0.0f;
  float under = 0.0f;
  float over = std::numeric_limits<float>::infinity();
  /// Whether a body can stand at `under`.
  bool carries = true;
  /// Unit vector off the solid at `under`, if it doesn't carry or the middle of
  /// the body is past the edge. Else 0.
  float off_x = 0.0f;
  float off_z = 0.0f;
};

/// Floors, walls and roofs of a land's structures, on top of the terrain's
/// height field. Each structure is a site with a grid. The floors of two sites
/// can overlap if their storeys differ.
///
/// ```
///   castle --PlanOf()--+
///   bridges, houses ---+--> StoreyPlan, ... --> Storeys --> Terrain::Step()
///   ...  --------------+                          |   | WorldGround::Meets()
///                                                 |   +---> StoreyPaths
///                                                 +-------> camera, picking
/// ```
class Storeys {
 public:
  /// Maximum height difference of a step onto another floor. Meters.
  static constexpr float kStep = 0.6f;
  /// Collision radius and height of a character. Meters.
  static constexpr float kBody = 0.4f;
  static constexpr float kHead = 1.8f;
  /// Obstacles below this height are stepped over. Meters.
  static constexpr float kKnee = 0.3f;
  /// Thickness of a floor for Clear(). Meters.
  static constexpr float kSlab = 0.35f;
  /// A roof or a floor further than this above a position doesn't shelter it.
  /// More than a storey and less than the height of a floating island. Meters.
  static constexpr float kShelter = 30.0f;
  /// A body in the air lands on a top this far above the soles. Meters.
  static constexpr float kLip = 0.1f;
  /// Part of a body's radius that can hang over an edge. Meters.
  static constexpr float kPerch = 0.12f;

  static constexpr int kLowest = -1;
  static constexpr int kMost = 16;

  struct Footing {
    int storey = 0;
    float height = 0.0f;
  };

  using Bounds = nanommo::Bounds;

  /// A plan with a uniform grid over it.
  class Site {
   public:
    explicit Site(StoreyPlan plan);

    const StoreyPlan& plan() const { return plan_; }
    /// Extent of the plan with a margin of 1 m.
    const Bounds& bounds() const { return bounds_; }
    /// Storeys with floors, ascending.
    const std::vector<int>& storeys() const { return storeys_; }
    /// Extent of the storey's floors.
    Bounds BoundsOf(int storey) const;

   private:
    friend class Storeys;

    int CellOf(float x, float z) const;
    /// The doorway that opens the walls at a place, or nullptr.
    const Doorway* Through(int cell, float x, float z, float height,
                           float room) const;

    StoreyPlan plan_;
    // Doorways with a higher `after` are shut.
    int stages_ = 0;
    Bounds bounds_;
    std::vector<int> storeys_;
    int across_ = 0;
    int down_ = 0;
    // Indexes of the parts that overlap each cell.
    std::vector<std::vector<uint16_t>> floors_in_;
    std::vector<std::vector<uint16_t>> solids_in_;
    std::vector<std::vector<uint16_t>> doorways_in_;
    std::vector<std::vector<uint16_t>> covers_in_;
  };

  /// The doorways with an `after` are shut.
  explicit Storeys(std::vector<StoreyPlan> plans);

  /// The same plans with the doorways open that need up to that many stages.
  Storeys Opened(int stages) const;

  /// In the order of the plans.
  const std::vector<Site>& sites() const { return sites_; }

  /// Whether a site covers the position. Elsewhere there's the ground alone.
  bool Has(float x, float z) const;

  /// Whether a site is within `room` meters of the box around a segment.
  bool Near(float from_x, float from_z, float to_x, float to_z,
            float room) const;

  /// Height of the floor at the position with a tolerance of 2 cm, or nullopt.
  std::optional<float> Height(int storey, float x, float z) const;

  /// False where a hole removes the ground, such as over a cellar stair.
  /// Swimmers pass the holes that span water.
  bool GroundOpen(float x, float z, bool swims = false) const;

  /// Closest floor within kStep of `height`. `ground` is the terrain height, or
  /// the level of a swimmer's soles.
  std::optional<Footing> Find(int storey, float height, float x, float z,
                              float ground, bool swims = false) const;

  /// Highest floor or ground up to kStep above `height`.
  Footing Under(float height, float x, float z, float ground) const;

  /// Whether an obstacle blocks a character standing at `height`.
  bool Blocked(float x, float z, float height) const;

  /// See Terrain::RoomAt(). `ground` is the level that carries a body on the
  /// ground or afloat.
  std::optional<Room> RoomAt(int storey, float level, float x, float z,
                             float ground, bool swims) const;

  /// Fraction of the segment before the first solid within `room` meters.
  /// `cut` leaves out the cutaway plans, for a camera.
  float Clear(const std::array<float, 3>& from, const std::array<float, 3>& to,
              float room, bool cut = false) const;

  /// Height of the highest roof or floor up to kShelter above `from`, or
  /// nullopt in the open.
  std::optional<float> Top(float x, float z, float from) const;

  /// Storeys with floors on any site, ascending.
  const std::vector<int>& storeys() const { return storeys_; }

 private:
  /// Heights by storey from kLowest. NaN without a floor or ground.
  using Heights = std::array<float, kMost>;

  /// Those that can cover the position, in the order of the plans.
  auto SitesBy(float x, float z) const {
    return grid_.Around(x, z) |
           std::views::transform(
               [this](uint16_t k) -> const Site& { return sites_[k]; });
  }

  Heights At(float x, float z, bool swims = false, bool cut = false) const;
  bool Inside(float x, float y, float z, float room, bool cut) const;
  bool Crosses(const std::array<float, 3>& from, const std::array<float, 3>& to,
               bool cut) const;

  std::vector<Site> sites_;
  BoxGrid grid_;
  std::vector<int> storeys_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_STOREYS_H_
