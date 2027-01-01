#ifndef NANOMMO_CLIENT_SCENERY_LAMPLIGHT_H_
#define NANOMMO_CLIENT_SCENERY_LAMPLIGHT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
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
  /// The lamps in rooms light what's in them, and the doors in between.
  enum class Where { kOutdoors, kDoorway, kIndoors };
  Mood At(Vector3 at, Vector3 normal, Where where = Where::kDoorway) const;

  Sight SightFrom(Vector3 at, float reach) const;

  struct Painting {
    /// Lamps burn by day too on what's indoors, which world.frag has from a
    /// share under 0.
    Where where = Where::kOutdoors;
    /// Lit from corner to corner, but for the smallest triangles. The stones
    /// and panes of others are each in one light.
    bool walls = false;
    /// From the triangle `first` to before `end`.
    int first = 0;
    int end = std::numeric_limits<int>::max();
  };
  /// Paints it on each triangle, on several threads.
  void Paint(Triangles& triangles, const Painting& as) const;
  void Paint(Triangles& triangles) const { Paint(triangles, Painting()); }

 private:
  /// What can light or shade the places in a box.
  struct Surroundings {
    std::vector<StillLight> lights;
    bool walls = false;
  };
  Surroundings Around(const BoundingBox& box) const;
  Mood By(const Surroundings& around, Vector3 at, Vector3 normal,
          Where where) const;
  // Cubes along a side of a block.
  static constexpr unsigned kBlock = 4;

  // From the corner at least_. Full() and Clear() take such places.
  Vector3 InCubes(Vector3 at) const;
  // By the cube's place along x, y and z.
  std::size_t BlockOf(unsigned i, unsigned j, unsigned k) const;
  static uint64_t BitOf(unsigned i, unsigned j, unsigned k);
  bool Full(Vector3 cube) const;
  /// Whether a block that the box touches has a full cube.
  bool Holds(const BoundingBox& box) const;
  void Fill(const Face& face);
  bool Clear(Vector3 from, Vector3 to) const;

  std::vector<StillLight> lights_;
  Vector3 least_{};
  Vector3 most_{};
  unsigned wide_ = 0;
  unsigned tall_ = 0;
  unsigned deep_ = 0;
  unsigned blocks_wide_ = 0;
  unsigned blocks_tall_ = 0;
  unsigned blocks_deep_ = 0;
  // A bit for each cube of a block.
  std::vector<uint64_t> blocks_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_LAMPLIGHT_H_
