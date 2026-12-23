#include "common/content/plants.h"

#include <functional>
#include <string>

#include "gtest/gtest.h"

#include "common/content/world.h"

namespace {

using nanommo::world::Plant;

Plant Poppy() {
  Plant plant;
  plant.set_name("poppy");
  plant.mutable_size()->set_smallest(0.4f);
  plant.set_spacing(1.0f);
  plant.set_share(0.5f);
  plant.set_highest(9.0f);
  plant.mutable_flower()->set_petals(5);
  plant.mutable_flower()->set_across(0.1f);
  plant.mutable_flower()->set_stalks(1);
  plant.mutable_flower()->add_colors(0xD8342CFF);
  return plant;
}

std::string Refusal(const std::function<void(Plant&)>& change) {
  nanommo::world::World world;
  nanommo::world::Biome& biome = *world.add_biomes();
  biome.set_name("hills");
  *biome.add_plants() = Poppy();
  change(*biome.mutable_plants(0));
  return std::string(nanommo::CheckPlants(world).message());
}

std::string RoadRefusal(
    const std::function<void(nanommo::world::Road&)>& change) {
  nanommo::world::World world;
  nanommo::world::Land& land = *world.add_lands();
  land.set_name("Hills");
  nanommo::world::Road& road = *land.add_roads();
  road.set_width(3.0f);
  road.add_through()->set_x(1.0f);
  road.add_through()->set_x(9.0f);
  change(road);
  return std::string(nanommo::CheckPlants(world).message());
}

TEST(Plants, TakesOneThatIsWhole) {
  EXPECT_EQ(Refusal([](Plant&) {}), "");
  EXPECT_EQ(Refusal([](Plant& plant) {
              plant.set_drift(12.0f);
              plant.set_drifts(0.3f);
              plant.set_nearest(1.0f);
              plant.set_furthest(3.0f);
            }),
            "");
}

TEST(Plants, NamesThePlantAndTheFieldItRefuses) {
  EXPECT_EQ(Refusal([](Plant& plant) { plant.set_share(1.5f); }),
            "the hills biome's plant \"poppy\" has a share of 1.5, which goes "
            "from 0 to 1");
  EXPECT_EQ(Refusal([](Plant& plant) { plant.clear_name(); }),
            "the hills biome's plant \"\" has no name");
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.set_spacing(0.0f);
            }).find("squares of 0 m"),
            std::string::npos);
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.mutable_size()->set_smallest(7.0f);
            }).find("a size from 7 to 7 m"),
            std::string::npos);
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.set_drift(10.0f);
            }).find("drifts 10 m across that cover 0"),
            std::string::npos);
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.set_lowest(9.0f);
            }).find("from 9 to 9 m over the sea"),
            std::string::npos);
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.set_nearest(3.0f);
              plant.set_furthest(2.0f);
            }).find("from 3 to 2 m from a tree"),
            std::string::npos);
}

TEST(Plants, RefusesAShapeThatCannotGrow) {
  EXPECT_NE(
      Refusal([](Plant& plant) { plant.clear_flower(); }).find("has no shape"),
      std::string::npos);
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.mutable_flower()->clear_colors();
            }).find("has no colors"),
            std::string::npos);
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.mutable_flower()->set_petals(2);
            }).find("2 petals, from 3 to 12"),
            std::string::npos);
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.mutable_fern()->set_fronds(90);
            }).find("90 fronds, from 3 to 12"),
            std::string::npos);
  EXPECT_NE(Refusal([](Plant& plant) {
              plant.mutable_bush()->add_colors(0x406030FF);
              plant.mutable_bush()->set_bloom(1.5f);
            }).find("a bloom of 1.5"),
            std::string::npos);
}

TEST(Plants, RefusesTwoOfAName) {
  nanommo::world::World world;
  nanommo::world::Biome& biome = *world.add_biomes();
  *biome.add_plants() = Poppy();
  EXPECT_TRUE(nanommo::CheckPlants(world).ok());
  *biome.add_plants() = Poppy();
  EXPECT_NE(nanommo::CheckPlants(world).message().find("two plants called"),
            std::string::npos);
}

TEST(Plants, RefusesAFloorOverAll) {
  nanommo::world::World world;
  nanommo::world::Floor& floor = *world.add_biomes()->mutable_floor();
  floor.set_mud_share(1.0f);
  EXPECT_TRUE(nanommo::CheckPlants(world).ok());
  floor.set_mud_share(1.1f);
  EXPECT_NE(nanommo::CheckPlants(world).message().find("mud_share of 1.1"),
            std::string::npos);
  floor.set_mud_share(1.0f);
  floor.set_patches_share(0.4f);
  EXPECT_NE(nanommo::CheckPlants(world).message().find("patches 0 m across"),
            std::string::npos);
}

TEST(Verges, AreOfPlantsOfTheLandsBiome) {
  nanommo::world::World world;
  nanommo::world::Biome& biome = *world.add_biomes();
  biome.set_name("hills");
  *biome.add_plants() = Poppy();
  nanommo::world::Land& land = *world.add_lands();
  land.set_name("Hills");
  land.set_biome("hills");
  nanommo::world::Verge& verge =
      *land.mutable_town()->mutable_stone_wall()->add_verges();
  verge.set_plant("poppy");
  verge.set_spacing(2.0f);
  EXPECT_EQ(nanommo::CheckPlants(world).message(), "");
  verge.set_plant("tulip");
  EXPECT_EQ(nanommo::CheckPlants(world).message(),
            "Hills's stone wall has \"tulip\" along it, which is none of the "
            "plants of the hills biome");
  verge.set_plant("poppy");
  verge.set_spacing(0.0f);
  EXPECT_EQ(nanommo::CheckPlants(world).message(),
            "Hills's stone wall has \"poppy\" each 0 m along it, which needs "
            "to be above 0");
}

TEST(Flyers, GatherRoundPlantsOfTheirBiome) {
  nanommo::world::World world;
  nanommo::world::Biome& biome = *world.add_biomes();
  *biome.add_plants() = Poppy();
  nanommo::world::Flyers& flyers = *biome.add_flyers();
  flyers.set_name("butterflies");
  flyers.add_colors(0xFFFFFFFF);
  flyers.set_count(3);
  flyers.set_span(0.2f);
  flyers.set_circle(2.0f);
  flyers.set_high(1.0f);
  flyers.set_pace(1.5f);
  flyers.set_beat(5.0f);
  flyers.add_among("poppy");
  EXPECT_EQ(nanommo::CheckPlants(world).message(), "");
  flyers.set_among(0, "tulip");
  EXPECT_NE(nanommo::CheckPlants(world).message().find(
                "\"butterflies\" gather round \"tulip\""),
            std::string::npos);
  flyers.clear_among();
  EXPECT_NE(nanommo::CheckPlants(world).message().find("from 0 to 0 m"),
            std::string::npos);
  flyers.set_highest(5.0f);
  EXPECT_TRUE(nanommo::CheckPlants(world).ok());
  flyers.set_count(40);
  EXPECT_NE(nanommo::CheckPlants(world).message().find("groups of 40"),
            std::string::npos);
}

TEST(Landmarks, NeedAKindAndASize) {
  nanommo::world::World world;
  nanommo::world::Landmark& landmark = *world.add_lands()->add_landmarks();
  landmark.set_size(12.0f);
  landmark.mutable_carcass()->set_ribs(7);
  EXPECT_TRUE(nanommo::CheckPlants(world).ok());
  landmark.mutable_carcass()->set_ribs(2);
  EXPECT_FALSE(nanommo::CheckPlants(world).ok());
  landmark.mutable_lighthouse();
  EXPECT_TRUE(nanommo::CheckPlants(world).ok());
  landmark.clear_size();
  EXPECT_FALSE(nanommo::CheckPlants(world).ok());
  landmark.set_size(12.0f);
  landmark.clear_kind();
  EXPECT_NE(nanommo::CheckPlants(world).message().find("needs a kind"),
            std::string::npos);
}

TEST(Roads, NeedAWidthAndTwoPlaces) {
  EXPECT_EQ(RoadRefusal([](auto&) {}), "");
  EXPECT_EQ(RoadRefusal([](auto& road) { road.set_lanterns(20.0f); }), "");
  EXPECT_NE(RoadRefusal([](auto& road) {
              road.clear_width();
            }).find("a road 0 m wide through 2 places"),
            std::string::npos);
  EXPECT_NE(RoadRefusal([](auto& road) {
              road.mutable_through()->RemoveLast();
            }).find("through 1 places"),
            std::string::npos);
  EXPECT_NE(RoadRefusal([](auto& road) {
              road.set_lanterns(1.0f);
            }).find("a lantern each 1 m"),
            std::string::npos);
}

}  // namespace
