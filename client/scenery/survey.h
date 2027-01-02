#ifndef NANOMMO_CLIENT_SCENERY_SURVEY_H_
#define NANOMMO_CLIENT_SCENERY_SURVEY_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "client/scenery/borderland.h"
#include "client/scenery/brooks.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// What stands and runs over a land, by squares of a meter.
class Survey {
 public:
  /// In meters, the furthest it looks for a tree, a road or fresh water.
  static constexpr float kFar = 12.0f;

  /// The land is a place in Lands(). Next to a seam, where the trees of the
  /// neighbor are unknown, trees are further away.
  Survey(const Terrain& terrain, const world::Land& own, int land,
         const Borderland& borderland = {});

  /// Keeps what grows off the brooks, and by their water.
  void Add(std::span<const Brook> brooks);

  /// Off trunks, boulders, buildings, the town, its paving, a castle on its
  /// crag, gates, fires, falls, bridges, roads and their lanterns.
  bool Free(float x, float z) const { return !At(taken_, x, z); }

  /// In meters from the bark of the nearest tree, or kFar.
  float ToTree(float x, float z) const { return Meters(tree_, x, z); }

  /// In meters from the edge of the nearest road or plowed ground, below 0 on
  /// it, or kFar.
  float ToRoad(float x, float z) const { return Meters(road_, x, z); }

  /// In meters from a lake or a river's bed, or kFar.
  float ToWater(float x, float z) const { return Meters(water_, x, z); }

  /// Color of the nearest road or plowed ground, or 0 for none.
  uint32_t earth(float x, float z) const { return At(earth_, x, z); }

  /// Squares along each side.
  int side() const { return side_; }

 private:
  // In meters over the least, 32 to a meter.
  static constexpr float kLeast = -4.0f;
  static constexpr float kParts = 15.0f;

  template <typename T>
  T At(const std::vector<T>& map, float x, float z) const {
    const int i = std::clamp(static_cast<int>(x - corner_.x), 0, side_ - 1);
    const int j = std::clamp(static_cast<int>(z - corner_.z), 0, side_ - 1);
    return map[static_cast<std::size_t>(j) * side_ + i];
  }
  float Meters(const std::vector<uint8_t>& map, float x, float z) const {
    return static_cast<float>(At(map, x, z)) / kParts + kLeast;
  }
  template <typename Visit>
  void Around(float x, float z, float reach, const Visit& visit);
  static bool Nearer(uint8_t& kept, float meters);
  void Take(float x, float z, float reach);
  // What isn't open rock floor in a castle that lies buried.
  void TakeRooms(const castle::Castle& castle, Place middle);

  Place corner_;
  int side_ = 0;
  std::vector<uint8_t> taken_;
  std::vector<uint8_t> tree_;
  std::vector<uint8_t> road_;
  std::vector<uint8_t> water_;
  std::vector<uint32_t> earth_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_SURVEY_H_
