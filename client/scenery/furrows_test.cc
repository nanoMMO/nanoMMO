#include "client/scenery/furrows.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <gtest/gtest.h>
#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/shapes.h"
#include "client/scenery/survey.h"
#include "client/scenery/undergrowth.h"
#include "common/content/plowed_fields.h"
#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::FieldPlan;

struct Plowed {
  Plowed()
      : world(*nanommo::ReadWorld(NANOMMO_CONTENT)),
        own(nanommo::LandOf(world, 0)),
        terrain(1 + own.seed(), nanommo::ShapeOf(world, 0)),
        field(own.plowed_fields(0)),
        plan(field) {}

  nanommo::world::World world;
  nanommo::world::Land own;
  nanommo::Terrain terrain;
  nanommo::world::PlowedField field;
  FieldPlan plan;
};

TEST(PlowedField, EndsAtAStraightLine) {
  const Plowed plowed;
  const nanommo::BuiltParts parts =
      nanommo::BuildPlowedField(plowed.terrain, plowed.field);
  float left = 0.0f;
  float right = 0.0f;
  float highest = 0.0f;
  for (const nanommo::Face& face : parts.solid) {
    for (const Vector3 corner : {face.a, face.b, face.c}) {
      const FieldPlan::Spot at = plowed.plan.At(corner.x, corner.z);
      if (std::abs(at.right - plowed.plan.plow().right) < 1.0f) {
        continue;
      }
      EXPECT_LT(at.past, FieldPlan::kLine + 1e-3f);
      EXPECT_GT(at.past, -plowed.field.furrows() - 1e-3f);
      const float up = corner.y - plowed.terrain.Height(corner.x, corner.z);
      EXPECT_LT(up, 0.2f);
      highest = std::max(highest, up);
      if (at.past > FieldPlan::kLine - 1e-3f) {
        left = std::min(left, at.right);
        right = std::max(right, at.right);
      }
    }
  }
  EXPECT_GT(highest, 0.1f);
  EXPECT_NEAR(left, -plowed.field.across() / 2.0f, 1e-3f);
  EXPECT_NEAR(right, plowed.field.across() / 2.0f, 1e-3f);
}

TEST(PlowedField, StandsInRowsPastTheLine) {
  const Plowed plowed;
  const nanommo::Plants& plants = nanommo::BiomeOf(0).plants();
  const std::vector<nanommo::Planted> rows =
      nanommo::PlaceRows(plowed.terrain, plowed.field, plants);
  ASSERT_GT(rows.size(), 150u);
  const float spacing = plowed.field.spacing();
  const FieldPlan::Spot first =
      plowed.plan.At(rows.front().at.x, rows.front().at.z);
  for (const nanommo::Planted& plant : rows) {
    EXPECT_EQ(plants.at(plant.plant).name(), plowed.field.plant());
    EXPECT_LT(plowed.plan.Outside(plant.at.x, plant.at.z), 0.0f);
    const FieldPlan::Spot at = plowed.plan.At(plant.at.x, plant.at.z);
    EXPECT_GT(at.past, FieldPlan::kLine);
    const float across = (at.right - first.right) / spacing;
    const float past = (at.past - first.past) / spacing;
    EXPECT_NEAR(across, std::round(across), 1e-3f);
    EXPECT_NEAR(past, std::round(past), 1e-3f);
  }
}

TEST(PlowedField, IsTakenGroundInTheColorOfItsSoil) {
  const Plowed plowed;
  const nanommo::Survey survey(plowed.terrain, plowed.own, 0);
  const float half = plowed.field.across() / 2.0f - 1.0f;
  for (float right = -half; right <= half; right += 1.0f) {
    for (const float past : {-5.0f, -2.0f, 2.0f, 6.0f}) {
      const nanommo::Place at = plowed.plan.Of({.right = right, .past = past});
      EXPECT_FALSE(survey.Free(at.x, at.z));
      if (past < 0.0f) {
        EXPECT_EQ(survey.earth(at.x, at.z), plowed.field.soil());
      }
    }
  }
}

TEST(PlowedField, PaintsTheGroundBelowItsRows) {
  const Plowed plowed;
  const nanommo::GroundPaint bare(plowed.terrain, nanommo::LookOf(0));
  nanommo::GroundPaint paint = bare;
  paint.AddRows(plowed.terrain, plowed.field, nanommo::BiomeOf(0));
  int painted = 0;
  for (int j = 0; j <= plowed.terrain.cells(); ++j) {
    for (int i = 0; i <= plowed.terrain.cells(); ++i) {
      const auto [x, z] = plowed.terrain.CornerAt(i, j);
      const Color was = bare.At(i, j);
      const Color is = paint.At(i, j);
      const bool same = was.r == is.r && was.g == is.g && was.b == is.b;
      const float outside = plowed.plan.Outside(x, z);
      if (outside > 1.0f || plowed.plan.At(x, z).past < -1.0f) {
        EXPECT_TRUE(same) << x << " " << z;
      } else if (outside < -1.0f && plowed.plan.At(x, z).past > 1.5f) {
        painted += same ? 0 : 1;
      }
    }
  }
  EXPECT_GT(painted, 10);
}

}  // namespace
