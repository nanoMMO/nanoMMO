#include "client/physics/physics.h"

#include <cmath>
#include <optional>
#include <vector>

#include "gtest/gtest.h"

#include "common/terrain/terrain.h"

namespace {
constexpr float kFrame = 1.0f / 60.0f;

std::vector<Vector3> Box(float half_x, float half_y, float half_z) {
  std::vector<Vector3> corners;
  for (const float x : {-half_x, half_x}) {
    for (const float y : {-half_y, half_y}) {
      for (const float z : {-half_z, half_z}) {
        corners.push_back({x, y, z});
      }
    }
  }
  return corners;
}

void Pass(nanommo::Physics& physics, float seconds) {
  for (int frame = static_cast<int>(std::lround(seconds / kFrame)); frame > 0;
       --frame) {
    physics.Update(kFrame);
  }
}

}  // namespace

TEST(Physics, DropsABodyThatComesToRestOnTheGround) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  const std::optional<int> bone = physics.Shape(Box(0.15f, 0.02f, 0.02f));
  ASSERT_TRUE(bone.has_value());

  const std::optional<nanommo::Physics::Id> dropped =
      physics.Drop({.shape = *bone,
                    .from = {.at = {1.0f, 1.2f, -1.0f}},
                    .velocity = {1.5f, 1.0f, 0.0f},
                    .spin = {0.0f, 2.0f, 5.0f}});
  ASSERT_TRUE(dropped.has_value());
  EXPECT_EQ(physics.bodies(), 1);
  EXPECT_EQ(physics.awake(), 1);
  Pass(physics, 0.2f);
  const nanommo::Placing falling = *physics.At(*dropped);
  EXPECT_GT(falling.at.x, 1.2f);
  EXPECT_GT(falling.at.y, 0.3f);

  Pass(physics, 4.0f);
  EXPECT_EQ(physics.awake(), 0);
  const nanommo::Placing lying = *physics.At(*dropped);
  EXPECT_NEAR(lying.at.y, 0.02f, 0.006f);
  EXPECT_GT(lying.at.x, falling.at.x);
  Pass(physics, 1.0f);
  const nanommo::Placing later = *physics.At(*dropped);
  EXPECT_EQ(later.at.x, lying.at.x);
  EXPECT_EQ(later.at.y, lying.at.y);
  EXPECT_EQ(later.turn.w, lying.turn.w);
}

TEST(Physics, TakesNoStepsWhileItsBodiesSleep) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  Pass(physics, 0.5f);
  EXPECT_EQ(physics.steps(), 0);

  const int box = *physics.Shape(Box(0.1f, 0.1f, 0.1f));
  const nanommo::Physics::Id lying =
      *physics.Drop({.shape = box, .from = {.at = {0.0f, 0.5f, 0.0f}}});
  Pass(physics, 0.5f);
  EXPECT_EQ(physics.steps(), 30);
  Pass(physics, 3.0f);
  ASSERT_EQ(physics.awake(), 0);
  const int taken = physics.steps();
  EXPECT_LT(taken, 180);
  Pass(physics, 2.0f);
  EXPECT_EQ(physics.steps(), taken);

  const nanommo::Physics::Id falling =
      *physics.Drop({.shape = box, .from = {.at = {3.0f, 0.5f, 0.0f}}});
  physics.Update(kFrame);
  EXPECT_EQ(physics.steps(), taken + 1);
  EXPECT_EQ(physics.awake(), 1);
  EXPECT_LT(physics.At(falling)->at.y, 0.5f);
  EXPECT_NEAR(physics.At(lying)->at.y, 0.1f, 0.006f);
}

TEST(Physics, TakesTwoStepsInALongFrameAndNoneOfMoreThanItsLongest) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  const int box = *physics.Shape(Box(0.1f, 0.1f, 0.1f));
  const nanommo::Physics::Id falling =
      *physics.Drop({.shape = box, .from = {.at = {0.0f, 50.0f, 0.0f}}});

  physics.Update(1.0f / 40.0f);
  EXPECT_EQ(physics.steps(), 2);
  const float before = physics.At(falling)->at.y;
  physics.Update(10.0f);
  EXPECT_EQ(physics.steps(), 5);
  EXPECT_GT(physics.At(falling)->at.y, before - 0.1f);
}

TEST(Physics, TakesTheOldestAwayAtItsMost) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  const int box = *physics.Shape(Box(0.05f, 0.05f, 0.05f));
  std::vector<nanommo::Physics::Id> dropped;
  for (int i = 0; i < nanommo::Physics::kMost; ++i) {
    dropped.push_back(*physics.Drop(
        {.shape = box,
         .from = {.at = {-4.0f + 0.5f * static_cast<float>(i % 16), 0.3f,
                         -1.0f + 0.5f * static_cast<float>(i / 16)}}}));
  }
  EXPECT_EQ(physics.bodies(), nanommo::Physics::kMost);
  EXPECT_TRUE(physics.At(dropped[0]).has_value());

  const nanommo::Physics::Id one_more =
      *physics.Drop({.shape = box, .from = {.at = {0.0f, 2.0f, 4.0f}}});
  EXPECT_EQ(physics.bodies(), nanommo::Physics::kMost);
  EXPECT_FALSE(physics.At(dropped[0]).has_value());
  EXPECT_TRUE(physics.At(dropped[1]).has_value());
  EXPECT_TRUE(physics.At(one_more).has_value());
  Pass(physics, 3.0f);
  EXPECT_EQ(physics.awake(), 0);
  EXPECT_NEAR(physics.At(dropped[1])->at.y, 0.05f, 0.006f);
  EXPECT_NEAR(physics.At(one_more)->at.y, 0.05f, 0.006f);
}

TEST(Physics, WakesWhatLayOnABodyThatIsRemoved) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  const int slab = *physics.Shape(Box(0.3f, 0.1f, 0.3f));
  const int box = *physics.Shape(Box(0.05f, 0.05f, 0.05f));
  const nanommo::Physics::Id under =
      *physics.Drop({.shape = slab, .from = {.at = {0.0f, 0.1f, 0.0f}}});
  const nanommo::Physics::Id over =
      *physics.Drop({.shape = box, .from = {.at = {0.0f, 0.26f, 0.0f}}});
  Pass(physics, 3.0f);
  ASSERT_EQ(physics.awake(), 0);
  ASSERT_NEAR(physics.At(over)->at.y, 0.25f, 0.01f);

  physics.Remove(under);
  EXPECT_EQ(physics.bodies(), 1);
  EXPECT_FALSE(physics.At(under).has_value());
  EXPECT_EQ(physics.awake(), 1);
  Pass(physics, 3.0f);
  EXPECT_EQ(physics.awake(), 0);
  EXPECT_NEAR(physics.At(over)->at.y, 0.05f, 0.006f);
}

TEST(Physics, LaysABodyOnTheSlopesOfAnIsland) {
  const nanommo::Terrain island(7, nanommo::IslandShape());
  nanommo::Physics physics;
  physics.set_land(island);
  const int box = *physics.Shape(Box(0.1f, 0.03f, 0.06f));
  std::vector<nanommo::Physics::Id> dropped;
  for (const float x : {-60.0f, -20.0f, 20.0f, 60.0f}) {
    for (const float z : {-50.0f, 0.0f, 50.0f}) {
      dropped.push_back(
          *physics.Drop({.shape = box,
                         .from = {.at = {x, island.Height(x, z) + 1.0f, z}},
                         .spin = {1.0f, 0.0f, 2.0f}}));
    }
  }
  Pass(physics, 6.0f);
  EXPECT_EQ(physics.awake(), 0);
  for (const nanommo::Physics::Id id : dropped) {
    const Vector3 at = physics.At(id)->at;
    const float over = at.y - island.Height(at.x, at.z);
    EXPECT_GT(over, 0.02f) << at.x << ", " << at.z;
    EXPECT_LT(over, 0.13f) << at.x << ", " << at.z;
  }
}

TEST(Physics, PutsABodyBackOnTheGroundWhoseMiddleIsUnderIt) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  const int bone = *physics.Shape(Box(0.15f, 0.02f, 0.02f));
  const nanommo::Physics::Id over =
      *physics.Drop({.shape = bone, .from = {.at = {0.0f, 0.3f, 0.0f}}});
  const nanommo::Physics::Id under =
      *physics.Drop({.shape = bone, .from = {.at = {3.0f, -0.3f, 0.0f}}});

  Pass(physics, 2.0f);

  EXPECT_EQ(physics.awake(), 0);
  EXPECT_NEAR(physics.At(over)->at.y, 0.02f, 0.006f);
  EXPECT_NEAR(physics.At(under)->at.y, 0.02f, 0.006f);
  EXPECT_NEAR(physics.At(under)->at.x, 3.0f, 0.01f);
}

TEST(Physics, TurnsABodyTwiceASecondAtItsFastest) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  const int bone = *physics.Shape(Box(0.15f, 0.02f, 0.02f));
  const nanommo::Physics::Id slow = *physics.Drop(
      {.shape = bone, .from = {.at = {0.0f, 50.0f, 0.0f}}, .spin = {6.0f}});
  const nanommo::Physics::Id fast = *physics.Drop(
      {.shape = bone, .from = {.at = {3.0f, 50.0f, 0.0f}}, .spin = {60.0f}});

  physics.Update(kFrame);

  const auto turned = [&](nanommo::Physics::Id id) {
    return 2.0f * std::acos(std::abs(physics.At(id)->turn.w));
  };
  EXPECT_NEAR(turned(slow), 6.0f * kFrame, 0.01f);
  EXPECT_NEAR(turned(fast), 4.0f * PI * kFrame, 0.01f);
}

TEST(Physics, MakesNoShapeOfPointsInALineAndDropsNoneWithoutALand) {
  nanommo::Physics physics;
  EXPECT_FALSE(
      physics.Shape({{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}}).has_value());
  EXPECT_FALSE(physics
                   .Shape({{0.0f, 0.0f, 0.0f},
                           {1.0f, 0.0f, 0.0f},
                           {2.0f, 0.0f, 0.0f},
                           {3.0f, 0.0f, 0.0f}})
                   .has_value());
  const std::optional<int> box = physics.Shape(Box(0.1f, 0.1f, 0.1f));
  ASSERT_TRUE(box.has_value());
  EXPECT_FALSE(physics.Drop({.shape = *box}).has_value());
  physics.Update(kFrame);
  EXPECT_EQ(physics.steps(), 0);

  physics.set_land(nanommo::Terrain());
  EXPECT_TRUE(physics.Drop({.shape = *box}).has_value());
  EXPECT_FALSE(physics.Drop({.shape = *box + 1}).has_value());
}

TEST(Physics, ForgetsItsShapesWithTheirBodies) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  const int box = *physics.Shape(Box(0.1f, 0.1f, 0.1f));
  const nanommo::Physics::Id dropped =
      *physics.Drop({.shape = box, .from = {.at = {0.0f, 1.0f, 0.0f}}});

  physics.Forget();

  EXPECT_EQ(physics.bodies(), 0);
  EXPECT_EQ(physics.awake(), 0);
  EXPECT_FALSE(physics.At(dropped).has_value());
  EXPECT_FALSE(physics.Drop({.shape = box}).has_value());
  const int again = *physics.Shape(Box(0.2f, 0.1f, 0.1f));
  EXPECT_EQ(again, box);
  EXPECT_TRUE(physics.Drop({.shape = again}).has_value());
}

TEST(Physics, DropsTheBodiesOfTheLandBefore) {
  nanommo::Physics physics;
  physics.set_land(nanommo::Terrain());
  const int box = *physics.Shape(Box(0.1f, 0.1f, 0.1f));
  const nanommo::Physics::Id before =
      *physics.Drop({.shape = box, .from = {.at = {0.0f, 1.0f, 0.0f}}});

  physics.set_land(nanommo::Terrain());
  EXPECT_EQ(physics.bodies(), 0);
  EXPECT_EQ(physics.awake(), 0);
  EXPECT_FALSE(physics.At(before).has_value());
  EXPECT_TRUE(physics.Drop({.shape = box, .from = {.at = {0.0f, 1.0f, 0.0f}}})
                  .has_value());
}
