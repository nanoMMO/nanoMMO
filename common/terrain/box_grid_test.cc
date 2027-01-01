#include "common/terrain/box_grid.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "gtest/gtest.h"

namespace nanommo {
namespace {

TEST(BoxGrid, HasEachBoxThatAPlaceIsIn) {
  const std::vector<Bounds> boxes = {{-30.0f, -20.0f, -12.0f, 9.0f},
                                     {-13.0f, 0.0f, 5.0f, 5.0f},
                                     {40.0f, 40.0f, 40.5f, 41.0f},
                                     {-3.0f, -3.0f, 70.0f, 50.0f}};
  const BoxGrid grid(boxes);
  for (float z = -25.0f; z <= 55.0f; z += 0.5f) {
    for (float x = -35.0f; x <= 75.0f; x += 0.5f) {
      const std::span<const uint16_t> around = grid.Around(x, z);
      EXPECT_TRUE(std::ranges::is_sorted(around));
      for (uint16_t k = 0; k < boxes.size(); ++k) {
        if (boxes[k].Has(x, z)) {
          EXPECT_TRUE(std::ranges::contains(around, k)) << x << " " << z;
        }
      }
    }
  }
}

TEST(BoxGrid, IsEmptyFarFromTheBoxes) {
  const std::vector<Bounds> boxes = {{0.0f, 0.0f, 4.0f, 4.0f},
                                     {90.0f, 0.0f, 94.0f, 4.0f}};
  const BoxGrid grid(boxes);
  EXPECT_TRUE(grid.Around(40.0f, 2.0f).empty());
  EXPECT_TRUE(grid.Around(-1.0f, 2.0f).empty());
  EXPECT_TRUE(
      grid.Around(std::numeric_limits<float>::quiet_NaN(), 2.0f).empty());
  EXPECT_TRUE(BoxGrid().Around(0.0f, 0.0f).empty());
}

}  // namespace
}  // namespace nanommo
