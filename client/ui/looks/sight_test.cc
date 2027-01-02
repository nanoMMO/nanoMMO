#include "client/ui/looks/sight.h"

#include <algorithm>
#include <optional>

#include <raylib.h>
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::looks::Seen;
using nanommo::looks::Sight;

constexpr float kHead = 1.8f;

const nanommo::Terrain& Land() {
  static const nanommo::Terrain land(
      1, nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  return land;
}

Vector3 Over(float x, float z, float up) {
  return {x, Land().Height(x, z) + up, z};
}

}  // namespace

TEST(Sight, HidesAHeadBehindATrunk) {
  ASSERT_FALSE(Land().trees().empty());
  const nanommo::Tree& tree = Land().trees().front();
  const Vector3 eye = Over(tree.x - 3.0f, tree.z, kHead);
  const Sight sight(Land(), eye);
  EXPECT_TRUE(sight.Hides(Over(tree.x + 3.0f, tree.z, kHead)));
  EXPECT_FALSE(sight.Hides(Over(tree.x - 1.5f, tree.z, kHead)));
}

TEST(Sight, HidesAHeadBehindATrunkFromACameraThatFollows) {
  const nanommo::Tree& tree = Land().trees().front();
  const Camera3D camera = {.position = Over(tree.x - 6.0f, tree.z, kHead),
                           .target = Over(tree.x + 3.0f, tree.z, kHead),
                           .up = {0.0f, 1.0f, 0.0f}};
  const Sight sight(Land(), camera.position, nanommo::Parting(camera));
  EXPECT_TRUE(sight.Hides(camera.target));
}

TEST(Sight, HidesAHeadBehindAHouse) {
  for (const nanommo::Footprint& building : Land().footprints()) {
    if (building.round || std::min(building.half_x, building.half_z) < 2.0f) {
      continue;
    }
    const float reach = building.half_x + building.half_z + 1.0f;
    const Vector3 eye = Over(building.x - reach, building.z, kHead);
    const Sight sight(Land(), eye);
    EXPECT_TRUE(sight.Hides(Over(building.x + reach, building.z, kHead)));
    return;
  }
  FAIL() << "the town has no houses";
}

TEST(Sight, ShowsAHeadBehindAFountainAndNoneBehindATower) {
  int fountains = 0;
  int towers = 0;
  for (const nanommo::Footprint& building : Land().footprints()) {
    if (!building.round || building.half_x < 1.5f) {
      continue;
    }
    const bool tower = building.top > 10.0f;
    if (!tower && !(building.carries && building.half_x > 3.0f)) {
      continue;
    }
    ++(tower ? towers : fountains);
    const float reach = building.half_x + 1.0f;
    const Sight sight(Land(), Over(building.x, building.z + reach, kHead));
    EXPECT_EQ(sight.Hides(Over(building.x, building.z - reach, kHead)), tower)
        << building.x << ", " << building.z;
  }
  EXPECT_GT(fountains, 0);
  EXPECT_GT(towers, 0);
}

TEST(Sight, LooksIntoTheHouseThatThePlayerIsIn) {
  ASSERT_FALSE(Land().rooms().empty());
  const nanommo::HouseRoom& room = Land().rooms().front();
  const Vector3 head = Over(room.x, room.z, kHead);
  const Vector3 eye = Over(room.x + 9.0f, room.z, 6.0f);
  EXPECT_TRUE(Sight(Land(), eye).Hides(head));
  EXPECT_FALSE(Sight(Land(), eye, std::nullopt, 0).Hides(head));
}

TEST(Sight, HidesAHeadUnderTheGround) {
  const Sight sight(Land(), Over(0.0f, 0.0f, 12.0f));
  EXPECT_TRUE(sight.Hides(Over(1.0f, 0.0f, -8.0f)));
}

TEST(Sight, FadesANameOutOnceItsHeadIsHidden) {
  const nanommo::Tree& tree = Land().trees().front();
  const Sight sight(Land(), Over(tree.x - 3.0f, tree.z, kHead));
  const Vector3 open = Over(tree.x - 1.5f, tree.z, kHead);
  const Vector3 behind = Over(tree.x + 3.0f, tree.z, kHead);
  Seen seen;
  float shown = 0.0f;
  int frame = 0;
  for (; frame < 60; ++frame) {
    shown = seen.Of(sight, 7, open, frame, 1.0f / 60.0f);
  }
  EXPECT_FLOAT_EQ(shown, 1.0f);
  for (; frame < 120; ++frame) {
    shown = seen.Of(sight, 7, behind, frame, 1.0f / 60.0f);
  }
  EXPECT_FLOAT_EQ(shown, 0.0f);
}
