#include "client/scenery/parted_towers.h"

#include <algorithm>
#include <functional>
#include <span>

#include <raymath.h>

#include "client/scenery/towers.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

namespace {

// Meters, of the foot, which is the widest part.
constexpr float kHalfWide = 1.9f;
// The tips of the claws, in heights of the figure.
constexpr float kTips = 1.21f;

BoundingBox BoxOf(const Figure& tower) {
  const Vector3 at = tower.position;
  return {.min = {at.x - kHalfWide, at.y, at.z - kHalfWide},
          .max = {at.x + kHalfWide, at.y + kTips * HeightOf(tower),
                  at.z + kHalfWide}};
}

}  // namespace

void PartedTowers::Pick(const Camera3D& camera,
                        std::span<const Figure> figures) {
  Clear();
  for (const Figure& figure : figures) {
    if (!figure.tower || figure.dissolve > 0.0f ||
        figure.to == protocol::MOTION_DEAD) {
      continue;
    }
    if (!gives_) {
      gives_.emplace(camera);
    }
    if (gives_->Reaches(BoxOf(figure), Parting::Of::kFurniture)) {
      towers_.push_back(&figure);
    }
  }
}

void PartedTowers::Clear() {
  gives_.reset();
  towers_.clear();
}

bool PartedTowers::Has(const Figure& figure) const {
  return std::ranges::contains(towers_, &figure);
}

int PartedTowers::Draw(const Uniforms& parting, const CubeBatch& cubes,
                       const std::function<bool(const Figure&)>& shown,
                       const std::function<Color(const Figure&)>& rock) const {
  if (!gives_ || towers_.empty()) {
    return 0;
  }
  gives_->Shade(parting, Parting::Of::kFurniture);
  parting.Set("trunkLeft", 1.0f);
  parting.Set("cutLeft", 1.0f);
  int stones = 0;
  for (const Figure* tower : towers_) {
    if (!shown(*tower)) {
      continue;
    }
    for (const Cube& stone : TowerCubes(*tower, rock(*tower))) {
      cubes.DrawAlone(parting, stone, 0.0f);
      ++stones;
    }
  }
  return stones;
}

}  // namespace nanommo
