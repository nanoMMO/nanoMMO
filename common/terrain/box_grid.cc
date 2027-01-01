#include "common/terrain/box_grid.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace nanommo {

BoxGrid::BoxGrid(std::span<const Bounds> boxes) {
  if (boxes.empty()) {
    return;
  }
  all_ = boxes.front();
  for (const Bounds& box : boxes) {
    all_ = {std::min(all_.x0, box.x0), std::min(all_.z0, box.z0),
            std::max(all_.x1, box.x1), std::max(all_.z1, box.z1)};
  }
  across_ = Column(all_.x1) + 1;
  const int down = Row(all_.z1) + 1;
  first_.reserve(static_cast<std::size_t>(across_) * down + 1);
  first_.push_back(0);
  for (int j = 0; j < down; ++j) {
    for (int i = 0; i < across_; ++i) {
      for (std::size_t k = 0; k < boxes.size(); ++k) {
        const Bounds& box = boxes[k];
        if (i >= Column(box.x0) && i <= Column(box.x1) && j >= Row(box.z0) &&
            j <= Row(box.z1)) {
          overlapping_.push_back(static_cast<uint16_t>(k));
        }
      }
      first_.push_back(static_cast<uint32_t>(overlapping_.size()));
    }
  }
}

std::span<const uint16_t> BoxGrid::Around(float x, float z) const {
  if (first_.empty() || !all_.Has(x, z)) {
    return {};
  }
  const std::size_t square = Row(z) * across_ + Column(x);
  return std::span(overlapping_)
      .subspan(first_[square], first_[square + 1] - first_[square]);
}

int BoxGrid::Column(float x) const {
  return static_cast<int>((x - all_.x0) / kSquare);
}

int BoxGrid::Row(float z) const {
  return static_cast<int>((z - all_.z0) / kSquare);
}

}  // namespace nanommo
