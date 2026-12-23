#ifndef NANOMMO_COMMON_TERRAIN_ROCK_SHAPE_H_
#define NANOMMO_COMMON_TERRAIN_ROCK_SHAPE_H_

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace nanommo {

/// Meters, y up.
struct Point {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
};

/// Stream of random numbers from a seed. The same on all machines.
class RockDice {
 public:
  explicit RockDice(uint32_t seed) : seed_(seed) {}

  float Between(float low, float high);

 private:
  uint32_t seed_;
  int32_t next_ = 0;
};

/// Value noise in [-1, 1].
float Noise3(uint32_t seed, Point at);

/// Share of the height that's under the ground.
inline constexpr float kRockSunk = 0.15f;

/// Diameter in meters from which a rock has the finer mesh and blocks movement.
inline constexpr float kBoulderSize = 1.2f;

/// The flat top of a rock, a plane through the first cut.
struct RockTop {
  /// Height at the middle, and its slopes along x and z.
  float height = 0.0f;
  float along_x = 0.0f;
  float along_z = 0.0f;
  /// False for a rock that leans.
  bool carries = true;
};

/// A ball with bumps, cut by planes, with its foot under y = 0.
struct RockShape {
  std::vector<Point> corners;
  std::vector<std::array<int, 3>> faces;
  /// Bit per cut that a corner lies on.
  std::vector<uint32_t> cuts;
  /// Shade per cut.
  std::vector<float> shades;
  float height = 0.0f;
  RockTop top;
};

/// `metres` is the diameter. The dice are at the numbers after the shape's.
RockShape ShapeOfRock(uint32_t seed, float metres, RockDice& dice);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_TERRAIN_ROCK_SHAPE_H_
