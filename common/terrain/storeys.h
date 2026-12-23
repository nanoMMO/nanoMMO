#ifndef NANOMMO_COMMON_TERRAIN_STOREYS_H_
#define NANOMMO_COMMON_TERRAIN_STOREYS_H_

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace nanommo {

/// Angle in turns, [0, 1). 0 is east, 0.25 south. The same on all machines.
float TurnOf(float x, float z);

/// Walkable surface of a storey, a rectangle or a ring sector. Meters.
struct Floor {
  enum class Rise { kNone, kEast, kSouth, kTurn };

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

  std::optional<float> Height(float at_x, float at_z) const;
};

struct StoreyPlan {
  std::vector<Floor> floors;
  std::vector<Obstacle> solids;
  std::vector<Doorway> doorways;
  std::vector<Cover> covers;
  /// Entrances at ground level, used by Paths::Route().
  std::vector<std::array<float, 2>> ways_in;
};

/// Levels of the soles that a body in the air can have at a place. Meters above
/// the sea.
///
/// ```
///   over   - - -   the head touches a ceiling
///            o
///   level   /|\   anywhere in between
///           / \
///   under  =====   top of a crate, else rest
///   rest   _____   floor of the storey, or the depth of a floating body
/// ```
struct Room {
  int storey = 0;
  float rest = 0.0f;
  float under = 0.0f;
  float over = std::numeric_limits<float>::infinity();
  /// Unit vector off the solid that carries the body, if its middle is past the
  /// edge. Else 0.
  float off_x = 0.0f;
  float off_z = 0.0f;
};

/// Floors, walls and roofs of a castle, on top of the terrain's height field.
class Storeys {
 public:
  /// Maximum height difference of a step onto another floor. Meters.
  static constexpr float kStep = 0.6f;
  /// Collision radius and height of a character. Meters.
  static constexpr float kBody = 0.4f;
  static constexpr float kHead = 1.8f;
  /// Obstacles below this height are stepped over. Meters.
  static constexpr float kKnee = 0.3f;
  /// A body in the air lands on a top this far above its soles. Meters.
  static constexpr float kLip = 0.1f;
  /// Part of a body's radius that can hang over an edge. Meters.
  static constexpr float kPerch = 0.12f;

  static constexpr int kLowest = -1;
  static constexpr int kMost = 16;

  struct Footing {
    int storey = 0;
    float height = 0.0f;
  };

  struct Bounds {
    float x0 = 0.0f;
    float z0 = 0.0f;
    float x1 = 0.0f;
    float z1 = 0.0f;

    bool Has(float x, float z) const {
      return x >= x0 && x <= x1 && z >= z0 && z <= z1;
    }
  };

  explicit Storeys(StoreyPlan plan);

  const StoreyPlan& plan() const { return plan_; }
  const Bounds& bounds() const { return bounds_; }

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
  float Clear(const std::array<float, 3>& from, const std::array<float, 3>& to,
              float room) const;

  /// Height of the highest roof or floor, or nullopt in the open.
  std::optional<float> Top(float x, float z) const;

  /// Storeys with floors, ascending.
  const std::vector<int>& storeys() const { return storeys_; }

  /// Extent of the storey's floors.
  Bounds BoundsOf(int storey) const;

 private:
  /// Heights by storey from kLowest. NaN without a floor or ground.
  using Heights = std::array<float, kMost>;

  int CellOf(float x, float z) const;
  Heights At(float x, float z, bool swims = false) const;
  /// Top of the doorway that opens the walls at a place, or nullopt.
  std::optional<float> Through(float x, float z, float height,
                               float room) const;
  bool Inside(float x, float y, float z, float room) const;
  bool Crosses(const std::array<float, 3>& from,
               const std::array<float, 3>& to) const;

  StoreyPlan plan_;
  Bounds bounds_;
  std::vector<int> storeys_;
  int across_ = 0;
  int down_ = 0;
  // Uniform grid of cells with the indexes of the overlapping parts.
  std::vector<std::vector<uint16_t>> floors_in_;
  std::vector<std::vector<uint16_t>> solids_in_;
  std::vector<std::vector<uint16_t>> doorways_in_;
  std::vector<std::vector<uint16_t>> covers_in_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_STOREYS_H_
