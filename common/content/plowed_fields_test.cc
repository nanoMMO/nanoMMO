#include "common/content/plowed_fields.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace {

using nanommo::FieldPlan;
using nanommo::Place;
using nanommo::world::PlowedField;

PlowedField Field() {
  PlowedField field;
  field.set_x(40.0f);
  field.set_z(-12.0f);
  field.set_across(18.0f);
  field.set_furrows(8.0f);
  field.set_rows(9.0f);
  field.set_furrow(0.9f);
  field.set_plant("barley");
  field.set_spacing(0.8f);
  return field;
}

std::string Refusal(const std::function<void(PlowedField&)>& change) {
  nanommo::world::World world;
  nanommo::world::Biome& biome = *world.add_biomes();
  biome.set_name("hills");
  biome.add_plants()->set_name("barley");
  nanommo::world::Land& land = *world.add_lands();
  land.set_name("Hills");
  land.set_biome("hills");
  *land.add_plowed_fields() = Field();
  change(*land.mutable_plowed_fields(0));
  return std::string(nanommo::CheckPlowedFields(world, land).message());
}

TEST(FieldPlan, TurnsWithTheWayThePlowWent) {
  PlowedField field = Field();
  const Place north = FieldPlan(field).Of({.past = 3.0f});
  EXPECT_NEAR(north.x, 40.0f, 1e-4f);
  EXPECT_NEAR(north.z, -15.0f, 1e-4f);
  field.set_facing(90.0f);
  const Place east = FieldPlan(field).Of({.past = 3.0f});
  EXPECT_NEAR(east.x, 43.0f, 1e-4f);
  EXPECT_NEAR(east.z, -12.0f, 1e-4f);

  field.set_facing(35.0f);
  const FieldPlan plan(field);
  const Place at = plan.Of({.right = 4.0f, .past = -2.0f});
  EXPECT_NEAR(plan.At(at.x, at.z).right, 4.0f, 1e-4f);
  EXPECT_NEAR(plan.At(at.x, at.z).past, -2.0f, 1e-4f);
}

TEST(FieldPlan, MeasuresToItsEdges) {
  PlowedField field = Field();
  field.set_facing(35.0f);
  const FieldPlan plan(field);
  const auto outside = [&](FieldPlan::Spot spot) {
    const Place at = plan.Of(spot);
    return plan.Outside(at.x, at.z);
  };
  EXPECT_NEAR(outside({.right = 11.0f}), 2.0f, 1e-4f);
  EXPECT_NEAR(outside({.past = -9.0f}), 1.0f, 1e-4f);
  EXPECT_NEAR(outside({.past = 12.0f}), 3.0f, 1e-4f);
  EXPECT_NEAR(outside({.past = 8.0f}), -1.0f, 1e-4f);
  const Place row = plan.Of({.past = 4.0f});
  EXPECT_NEAR(plan.FromFurrows(row.x, row.z), 4.0f, 1e-4f);
}

TEST(PlowedFields, HaveTheirPlowInAFurrowBesideTheMiddle) {
  PlowedField field = Field();
  field.set_facing(35.0f);
  const FieldPlan plan(field);
  const float furrows =
      plan.plow().right / field.furrow() + 0.5f * nanommo::FurrowsIn(field);
  EXPECT_NEAR(furrows, std::round(furrows), 1e-4f);
  EXPECT_GT(plan.plow().right, 1.5f);
  const nanommo::Footprint plow = nanommo::PlowOf(field);
  const FieldPlan::Spot at = plan.At(plow.x, plow.z);
  EXPECT_LT(at.past, 0.0f);
  EXPECT_LT(at.past + plow.half_z, FieldPlan::kLine);
}

TEST(PlowedFields, AreRefusedWithTheirPlace) {
  EXPECT_EQ(Refusal([](PlowedField&) {}), "");
  EXPECT_EQ(Refusal([](PlowedField& field) { field.clear_rows(); }),
            "Hills has a field at 40, -12 whose width, furrows and rows each "
            "need a length above 0");
  EXPECT_EQ(Refusal([](PlowedField& field) { field.set_furrow(0.1f); }),
            "Hills has a field at 40, -12 with a furrow each 0.1 m, which goes "
            "from 0.3 m to its width");
  EXPECT_EQ(Refusal([](PlowedField& field) { field.clear_spacing(); }),
            "Hills has a field at 40, -12 with a plant each 0 m, where the "
            "closest is 0.2 m");
  EXPECT_EQ(Refusal([](PlowedField& field) { field.set_plant("rice"); }),
            "Hills has a field at 40, -12 with rows of \"rice\", which is none "
            "of the plants of the hills biome");
}

TEST(PlowedFields, AreFreeOfTreesAndBouldersWithASolidPlow) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  int fields = 0;
  for (int land = 0; land < world.lands_size(); ++land) {
    const nanommo::world::Land own = nanommo::LandOf(world, land);
    if (own.plowed_fields().empty()) {
      continue;
    }
    for (const uint32_t seed : {1u + own.seed(), 2u, 7u}) {
      const nanommo::Terrain terrain(seed, nanommo::ShapeOf(world, land));
      for (const PlowedField& field : own.plowed_fields()) {
        ++fields;
        const FieldPlan plan(field);
        for (const nanommo::Tree& tree : terrain.trees()) {
          EXPECT_GT(plan.Outside(tree.x, tree.z), 0.0f);
        }
        for (const nanommo::Rock& rock : terrain.rocks()) {
          EXPECT_GT(plan.Outside(rock.x, rock.z), 0.0f);
        }
        const nanommo::Footprint plow = nanommo::PlowOf(field);
        EXPECT_FALSE(terrain.Walkable(plow.x, plow.z));
        EXPECT_TRUE(terrain.Walkable(field.x(), field.z()));
      }
    }
  }
  EXPECT_GT(fields, 0);
}

}  // namespace
