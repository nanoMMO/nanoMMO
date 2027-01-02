#ifndef NANOMMO_CLIENT_SCENERY_ROOTS_H_
#define NANOMMO_CLIENT_SCENERY_ROOTS_H_

#include <array>
#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/bark.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class Soil;

/// How a trunk goes into the ground, in meters.
struct Butt {
  uint32_t seed = 0;
  /// The trunk's radius over the flare and at the ground.
  float girth = 0.5f;
  float flare = 0.7f;
  /// Players come this near, and the roots lie low from there on.
  float solid = 1.0f;
  int roots = 5;
  /// How high up the trunk a root starts, how far out it ends and half the
  /// width, in girths.
  float rise = 1.5f;
  float spread = 3.6f;
  float width = 0.4f;
  /// The share of the roots that part in two.
  float forks = 0.6f;
  /// In radians, as TreeTransformAt turns the tree that it's a part of.
  float yaw = 0.0f;
};

Butt BroadleafButt(uint32_t seed, float girth, float solid);
/// Thinner roots than a broad-leaved tree has, and more of them.
Butt FirButt(uint32_t seed, float girth, float solid);

/// The trunk's radius that high over the ground.
float FlaredAt(const Butt& butt, float height);

/// Where a root runs from the trunk out, with the trunk's middle at 0, 0 and
/// the tree's yaw left out.
struct Root {
  struct Knot {
    Vector2 at{};
    /// How high the root's back is over the ground, or below 0 under it.
    float back = 0.0f;
    float half = 0.0f;
  };
  std::vector<Knot> knots;
  /// Off another root.
  bool fork = false;
};

/// The same for the same foot on each machine.
std::vector<Root> RootsOf(const Butt& butt);

/// On flat ground at y = 0, half buried.
void AddRoots(std::vector<Face>& faces, const Butt& butt, Color bark,
              Rind rind = Rind::kGrooved);

/// Lays what's bark on the ground round a place, from the height at the place,
/// less and less up the trunk.
void LayDown(std::vector<Face>& faces, Vector3 at, const Butt& butt,
             const Terrain& terrain);

/// The bare earth and the litter round a trunk, which reach out along the
/// roots.
class Bed {
 public:
  Bed(Vector3 at, const Butt& butt);

  /// How much of the ground's color it takes there, from 0 to 1.
  float At(float x, float z) const;

  void AddTo(Triangles& marks, const Soil& soil) const;

 private:
  static constexpr int kSides = 16;

  float RimAt(float turn) const;

  Vector3 at_{};
  uint32_t seed_ = 0;
  float inner_ = 0.0f;
  std::array<float, kSides> rims_{};
};

/// Has the bark of the triangles from `first` on take the ground's color where
/// it goes into it.
void Blend(Triangles& triangles, int first, Vector3 middle, const Butt& butt,
           const Bed& bed, const Soil& soil);

/// The same for a rock that wide, on ground with that share of litter. Stains
/// the foot and gives the moss a color.
void BlendRock(Triangles& triangles, int first, float metres, float litter,
               const Stones& stones, const Soil& soil);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ROOTS_H_
