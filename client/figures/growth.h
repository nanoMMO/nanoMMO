#ifndef NANOMMO_CLIENT_FIGURES_GROWTH_H_
#define NANOMMO_CLIENT_FIGURES_GROWTH_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// Throws the same numbers for the same seed.
class Dice {
 public:
  explicit Dice(uint32_t seed) : seed_(seed) {}

  /// From 0 up to 1.
  float Throw();
  float Between(float least, float most) {
    return least + (most - least) * Throw();
  }

 private:
  uint32_t seed_;
  uint32_t thrown_ = 0;
};

/// A line of a pattern on the ground, in meters from the middle of the pattern.
struct Twig {
  Vector2 from;
  Vector2 to;
  /// As shares of the pattern's widest.
  float wide_from = 1.0f;
  float wide_to = 1.0f;
  /// When the growth reaches both ends, from 0 to 1.
  float starts = 0.0f;
  float ends = 1.0f;
  /// 0 for an arm, 1 for what branches off it, and so on.
  int depth = 0;
};

/// Six arms alike, each with a mirror image down the middle, as snow grows.
/// One arm goes the way of `ahead`, in radians from z toward x.
std::vector<Twig> GrowSnowflake(uint32_t seed, float reach, float ahead = 0.0f);

/// The figure that lightning burns into the ground, as Lichtenberg's.
std::vector<Twig> GrowRoots(uint32_t seed, float reach);

/// A stretch of a bolt of lightning.
struct Bough {
  Vector3 from;
  Vector3 to;
  float wide = 1.0f;
  float starts = 0.0f;
  float ends = 1.0f;
  int depth = 0;
};

/// A channel between the two that wanders and forks, with depth 0 all the way.
std::vector<Bough> GrowLightning(uint32_t seed, Vector3 from, Vector3 to);

/// Ground that breaks along spokes, with the points where rings cross them.
struct Fracture {
  static constexpr int kRings = 4;

  int spokes = 0;
  std::vector<Vector2> points;

  Vector2 At(int spoke, int ring) const {
    return points[(spoke % spokes) * kRings + ring];
  }
};

Fracture Crack(uint32_t seed, int spokes, float reach);

/// The corners of the star {points/step}, in the order a pen goes round it, in
/// a circle of one, ending where it starts.
std::vector<Vector2> StarPolygon(int points, int step);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_GROWTH_H_
