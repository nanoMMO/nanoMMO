#ifndef NANOMMO_CLIENT_SCENERY_ARCH_H_
#define NANOMMO_CLIENT_SCENERY_ARCH_H_

#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"

namespace nanommo {

/// A pointed arch of cut stones, facing z, on its steps at y = 0. In meters.
struct Arch {
  /// Half the way through, and the height its sides are straight to.
  float half = 1.75f;
  float straight = 3.1f;
  /// The radius of each side's curve, over half.
  float curve = 2.9f;
  float thick = 0.8f;
  float deep = 1.1f;

  /// The top of the way through.
  float top() const;
};

/// How high the way through starts, on top of the steps.
inline constexpr float kArchSteps = 0.45f;

/// With gaps between them, for the light of the core to show.
std::vector<Face> ArchStones(const Arch& arch, Color color, uint32_t seed);

/// White, and a little inside the stones.
std::vector<Face> ArchCore(const Arch& arch);

/// The rim of the way through, from its left foot over the top to the right.
std::vector<Vector2> ArchRim(const Arch& arch, int sides);

/// Where a rune is cut into the front of a stone.
struct ArchRune {
  Vector3 at{0.0f, 0.0f, 0.0f};
  /// In radians, how far its top leans to the right.
  float lean = 0.0f;
  /// From 0 on the two sides to kArchRuneSteps - 1 on the keystone.
  int step = 0;
};
inline constexpr int kArchRuneSteps = 8;

std::vector<ArchRune> ArchRunes(const Arch& arch);

/// A bowl on a foot, with its fire at kBrazier over the ground.
std::vector<Face> BrazierStones(Color color, uint32_t seed);
inline constexpr float kBrazier = 1.05f;

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ARCH_H_
