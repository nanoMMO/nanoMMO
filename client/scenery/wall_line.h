#ifndef NANOMMO_CLIENT_SCENERY_WALL_LINE_H_
#define NANOMMO_CLIENT_SCENERY_WALL_LINE_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Center line of a town's stone wall as a table. `along` is in meters from
/// the east gate through south, west and north, and wraps around.
class WallLine {
 public:
  struct Run {
    float from = 0.0f;
    float to = 0.0f;
  };

  WallLine(const Terrain& terrain, const world::Town& town);

  float length() const { return length_; }

  /// Between two gates, or one of length() for a wall without gates.
  const std::vector<Run>& runs() const { return runs_; }

  /// `out` is from the center line, below 0 inside the town, and `up` is from
  /// the ground under the line, averaged over a few meters.
  Vector3 At(float along, float out, float up) const;

  /// Unit normal, horizontal.
  Vector3 Outward(float along) const;

  /// The terrain's height there in the units of `up`.
  float Floor(float along, float out) const;

  /// False in the sea, on a boulder or on a tree.
  bool Stands(float along) const;
  bool InABuilding(float along) const;

 private:
  struct Sample {
    Vector3 at{};
    Vector3 out{};
  };
  Sample Between(float along) const;

  const Terrain& terrain_;
  float length_ = 0.0f;
  float step_ = 1.0f;
  std::vector<Sample> samples_;
  std::vector<Run> runs_;
};

/// The faces of a wall without its relief.
class WallShape {
 public:
  /// Thicker part of the outer face, up to `tall` and `half` to either side.
  struct Buttress {
    float along = 0.0f;
    float half = 0.0f;
    float tall = 0.0f;
    float deep = 0.0f;
  };

  explicit WallShape(const world::StoneWall& wall);

  /// Distance of either face from the center line.
  float Face(float up) const;

  int courses() const { return static_cast<int>(bases_.size()) - 1; }

  /// Lower edge of a course. That of courses() is the top of the whole wall.
  float Edge(int course, float along) const;

  /// Courses that have fallen off the top.
  int Lost(float along) const;

  float Top(float along) const { return Edge(courses() - Lost(along), along); }

  void Add(const Buttress& buttress) { buttresses_.push_back(buttress); }
  const std::vector<Buttress>& buttresses() const { return buttresses_; }

  /// Distance of a buttress's face from the wall's, 0 elsewhere.
  float Relief(float along, float up) const;

 private:
  float height_ = 0.0f;
  float half_ = 0.0f;
  float batter_ = 0.0f;
  float course_ = 0.0f;
  float uneven_ = 0.0f;
  float worn_ = 0.0f;
  uint32_t seed_ = 0;
  std::vector<float> bases_;
  std::vector<Buttress> buttresses_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_WALL_LINE_H_
