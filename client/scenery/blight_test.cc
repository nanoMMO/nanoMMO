#include "client/scenery/blight.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/render/cells.h"
#include "common/content/world.h"
#include "common/terrain/blight.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::Blighted;
using nanommo::Cuboid;
using nanommo::Terrain;

Terrain Meadows() {
  return Terrain(1,
                 nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
}

Blighted Whole(uint32_t id) {
  return {.id = id, .x = 70.0f, .z = 20.0f, .radius = 6.0f, .grown = 1.0f};
}

std::vector<Cuboid> CellsOf(const Terrain& terrain, const Blighted& patch) {
  return nanommo::Overrun(terrain, patch, [](float, float) { return GREEN; });
}

bool Over(const std::vector<Cuboid>& cells, float x, float z) {
  for (const Cuboid& cell : cells) {
    if (std::abs(x - cell.middle.x) <= cell.half.x &&
        std::abs(z - cell.middle.z) <= cell.half.z) {
      return true;
    }
  }
  return false;
}

TEST(Blight, HasCellsWhereThePatchHurtsAndFewElsewhere) {
  const Terrain terrain = Meadows();
  for (uint32_t id = 1; id < 6; ++id) {
    const Blighted patch = Whole(id);
    const std::vector<Cuboid> cells = CellsOf(terrain, patch);
    int hurts = 0;
    int shown = 0;
    int safe = 0;
    int strayed = 0;
    for (float z = 11.1f; z < 29.0f; z += 0.37f) {
      for (float x = 61.1f; x < 79.0f; x += 0.37f) {
        const bool over = Over(cells, x, z);
        if (nanommo::Covers(patch, x, z)) {
          ++hurts;
          shown += over ? 1 : 0;
        } else {
          ++safe;
          strayed += over ? 1 : 0;
        }
      }
    }
    ASSERT_GT(hurts, 60) << id;
    EXPECT_GT(shown, 0.88f * hurts) << id;
    EXPECT_LT(strayed, 0.08f * safe) << id;
  }
}

TEST(Blight, StaysOverTheGroundAndUnderTheHip) {
  const Terrain terrain = Meadows();
  float tallest = 0.0f;
  for (uint32_t id = 1; id < 6; ++id) {
    for (const Cuboid& cell : CellsOf(terrain, Whole(id))) {
      const float over = cell.middle.y + cell.half.y -
                         terrain.Height(cell.middle.x, cell.middle.z);
      EXPECT_GT(over, 0.0f) << id;
      EXPECT_LT(over, 1.2f) << id;
      tallest = std::max(tallest, over);
    }
  }
  EXPECT_GT(tallest, 0.5f);
}

}  // namespace
