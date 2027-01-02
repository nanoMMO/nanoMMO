#ifndef NANOMMO_COMMON_CONTENT_SCATTER_H_
#define NANOMMO_COMMON_CONTENT_SCATTER_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "absl/functional/function_ref.h"

#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// 32-bit FNV-1a.
uint32_t SeedOf(std::string_view name);

/// The middle of the plant's size. Meters.
float UsualSize(const world::Plant& plant);

/// Seed and origin of the noise in a land's ground and plants.
struct NoiseOrigin {
  uint32_t seed = 0;
  Place middle;

  LocalPlace Local(float x, float z) const {
    return {.x = x - middle.x, .z = z - middle.z};
  }
};
NoiseOrigin OriginOf(const Terrain& terrain);

/// Where and how a plant of a Scatter grows.
struct Sprout {
  float x = 0.0f;
  float z = 0.0f;
  /// Rise of the ground to the east and the south. Meters per meter.
  float east = 0.0f;
  float south = 0.0f;
  /// Multiple of UsualSize().
  float scale = 1.0f;
  /// Radians.
  float yaw = 0.0f;
  /// Uniform random numbers in [0, 1). The tint picks one of the colors.
  float dice = 0.0f;
  float tint = 0.0f;
};

/// One of a biome's plants on a grid over a land, with at most one in a cell.
/// Deterministic, so that the server and the clients find the same ones.
class Scatter {
 public:
  /// Meters from the bark of the nearest tree.
  using ToTree = absl::FunctionRef<float(float x, float z)>;
  /// Share of a place that the plant has, [0, 1].
  using Room = absl::FunctionRef<float(float x, float z)>;
  static float Everywhere(float /*x*/, float /*z*/) { return 1.0f; }

  /// Refers to both.
  Scatter(const Terrain& terrain, const world::Plant& plant);
  /// `origin` is that of the plant's land, which is the terrain or a neighbor.
  Scatter(const Terrain& terrain, const world::Plant& plant,
          const NoiseOrigin& origin);

  /// Cells along a side.
  int across() const { return across_; }

  uint32_t seed() const { return seed_; }

  const world::Plant& plant() const { return *plant_; }

  /// [0, 1], by the height, the trees and the plant's drifts.
  float DensityAt(float x, float z, ToTree to_tree) const;

  /// Cells in a row that Grows() is for.
  static constexpr int kStretch = 16;
  /// Whether the plant can grow in the cells from `i` to before `i` + kStretch,
  /// by the ground and the height. Skips the sea around an island and the air
  /// around floating ones.
  bool Grows(int i, int j) const;

  /// The plant in the cell of a column and a row, or nullopt. Leaves
  /// Plant.inland, the roads and the buildings to the caller. Less `room`
  /// leaves some of them out, and the others as they are.
  std::optional<Sprout> In(int i, int j, ToTree to_tree,
                           Room room = Everywhere) const;

 private:
  /// By columns and rows from the corner of the plant's land.
  Place At(float i, float j) const;

  const Terrain* terrain_;
  const world::Plant* plant_;
  NoiseOrigin origin_;
  uint32_t seed_;
  int across_;
  /// Lower bound of the noise in the drifts.
  float over_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_SCATTER_H_
