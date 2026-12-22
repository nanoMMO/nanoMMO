#ifndef NANOMMO_COMMON_TERRAIN_STOREYS_H_
#define NANOMMO_COMMON_TERRAIN_STOREYS_H_

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace nanommo {

/// Of a full turn, from 0 at east through south, the same on all machines.
float TurnOf(float x, float z);

/// Part of a storey to stand on, a rectangle or part of a ring, in meters.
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
  /// In turns.
  float from = 0.0f;
  float sweep = 1.0f;
  /// Over the sea, where the rise starts and where it ends.
  float low = 0.0f;
  float high = 0.0f;
  Rise rise = Rise::kNone;
  /// Takes away the storey's floors before it, or on storey 0 the ground.
  bool hole = false;

  bool Has(float x, float z) const;
  float Height(float x, float z) const;
};

/// A wall or a thing in the way, a box or a ring, from low up to high.
struct Obstacle {
  bool round = false;
  float x = 0.0f;
  float z = 0.0f;
  float half_x = 0.0f;
  float half_z = 0.0f;
  float inner = 0.0f;
  float outer = 0.0f;
  /// A ring's part, in turns.
  float from = 0.0f;
  float sweep = 1.0f;
  float low = 0.0f;
  float high = 0.0f;
  /// No doorway cuts through it, as through a table.
  bool whole = false;
  /// Sight and blows go over it or through it, as with a rail.
  bool open = false;

  /// In meters from its side, or 0 inside it.
  float Away(float at_x, float at_z) const;
};

/// A way through the walls it crosses.
struct Doorway {
  float x = 0.0f;
  float z = 0.0f;
  /// People go through it along x, or else along z.
  bool along_x = false;
  float half = 0.0f;
  /// How far it goes either side of its middle.
  float reach = 0.0f;
  float sill = 0.0f;
  float top = 0.0f;
};

/// A roof or a vault, for the camera to stay on one side of.
struct Cover {
  enum class Kind { kFlat, kGableX, kGableZ, kHipped, kCone };

  Kind kind = Kind::kFlat;
  /// A cone's middle and its radius, twice.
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
  /// On the ground, from the land around it.
  std::vector<std::array<float, 2>> ways_in;
};

/// Places over each other on one land, such as a castle's.
class Storeys {
 public:
  /// In meters up or down, for a step onto another floor.
  static constexpr float kStep = 0.6f;
  /// The radius and the height of a walker.
  static constexpr float kBody = 0.4f;
  static constexpr float kHead = 1.8f;
  /// What a walker steps over.
  static constexpr float kKnee = 0.3f;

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

  /// Of the storey's floor there or a centimeter or two away, or none.
  std::optional<float> Height(int storey, float x, float z) const;

  /// False under a stair or over a cellar's.
  bool GroundOpen(float x, float z) const;

  /// The floor nearest in height within a step, where ground is the terrain's.
  std::optional<Footing> Find(int storey, float height, float x, float z,
                              float ground) const;

  /// The highest floor or ground up to a step over the height.
  Footing Under(float height, float x, float z, float ground) const;

  /// Whether a wall is in the way of a walker with their feet at the height.
  bool Blocked(float x, float z, float height) const;

  /// The share of the straight way that's clear of walls, floors and roofs by
  /// `room` meters.
  float Clear(const std::array<float, 3>& from, const std::array<float, 3>& to,
              float room) const;

  /// Of the highest roof or floor over the place, or none in the open.
  std::optional<float> Top(float x, float z) const;

  /// The storeys that have floors, from the lowest.
  const std::vector<int>& storeys() const { return storeys_; }

  /// Of one storey's floors.
  Bounds BoundsOf(int storey) const;

 private:
  /// By storey from kLowest, NaN where there's no floor. The ground is open
  /// where its own isn't NaN.
  using Heights = std::array<float, kMost>;

  int CellOf(float x, float z) const;
  Heights At(float x, float z) const;
  bool Through(float x, float z, float height, float room) const;
  bool Inside(float x, float y, float z, float room) const;
  bool Crosses(const std::array<float, 3>& from,
               const std::array<float, 3>& to) const;

  StoreyPlan plan_;
  Bounds bounds_;
  std::vector<int> storeys_;
  int across_ = 0;
  int down_ = 0;
  // By cell, what's in it or near it.
  std::vector<std::vector<uint16_t>> floors_in_;
  std::vector<std::vector<uint16_t>> solids_in_;
  std::vector<std::vector<uint16_t>> doorways_in_;
  std::vector<std::vector<uint16_t>> covers_in_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_STOREYS_H_
