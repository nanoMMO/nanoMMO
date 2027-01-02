#ifndef NANOMMO_CLIENT_SCENERY_PLANTS_H_
#define NANOMMO_CLIENT_SCENERY_PLANTS_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "common/content/world.pb.h"

namespace nanommo {

/// Three make a triangle, seen from both sides.
struct PlantCorner {
  Vector3 at{};
  /// Added up from kTinted, kGlowing and kLeaf.
  float marks = 0.0f;
  Vector3 normal{};
  /// Of a leaf, the alpha is a shade that the inks leave alone.
  Color color{};
  /// From BarkGrain(), or 0 for what isn't bark.
  Vector2 grain{};
};

/// The corner takes the color that the plant drew, times the corner's.
inline constexpr float kTinted = 1.0f;
/// It gives off the plant's glow.
inline constexpr float kGlowing = 2.0f;
/// It's lit as the leaves of a crown are, by a normal that points out of the
/// bush.
inline constexpr float kLeaf = 4.0f;

/// At the middle size, with the foot at the origin. From afar it makes
/// do with a few triangles.
std::vector<PlantCorner> GrowPlant(const world::Plant& plant, uint32_t seed,
                                   bool far);

/// What a plant draws one of, or none for a kind colored another way.
std::vector<Color> PlantColors(const world::Plant& plant);

/// The mean of the plant's colors, for the ground it grows on.
Color PlantColor(const world::Plant& plant);

/// Whether the wind and feet bend it.
bool Bends(const world::Plant& plant);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_PLANTS_H_
