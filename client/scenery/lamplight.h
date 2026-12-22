#ifndef NANOMMO_CLIENT_SCENERY_LAMPLIGHT_H_
#define NANOMMO_CLIENT_SCENERY_LAMPLIGHT_H_

#include <array>
#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/render/triangles.h"
#include "client/scenery/carpentry.h"

namespace nanommo {

/// How far a light gets before a wall, as a share of its reach, on ways that
/// turn from +x to +z.
using Sight = std::array<float, 48>;

/// Works out the light of a town's lanterns and windows, and how shut in its
/// corners are, once as the land loads.
class Lamplight {
 public:
  /// In meters, a side of the cubes that a wall or a roof fills.
  static constexpr float kCube = 0.25f;

  Lamplight(const std::vector<Raised>& pieces, std::vector<StillLight> lights);

  /// Whether the box holds something that stands in the light or the shade.
  bool Touches(const BoundingBox& box) const;

  /// lamp is 1 beside a street lantern, and shut is 1 for no sky at all.
  struct Mood {
    float lamp = 0.0f;
    float shut = 0.0f;
  };
  Mood At(Vector3 at, Vector3 normal) const;

  Sight SightFrom(Vector3 at, float reach) const;

  /// Paints it on each triangle, on several threads.
  void Paint(Triangles& triangles) const;

 private:
  bool Full(Vector3 at) const;
  void Fill(const Face& face);
  bool Clear(Vector3 from, Vector3 to) const;

  std::vector<StillLight> lights_;
  Vector3 least_{};
  Vector3 most_{};
  int wide_ = 0;
  int tall_ = 0;
  int deep_ = 0;
  std::vector<uint8_t> cubes_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_LAMPLIGHT_H_
