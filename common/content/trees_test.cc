#include "common/content/trees.h"

#include <functional>
#include <string>

#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "common/content/buildings.h"
#include "common/content/world.h"

namespace {

nanommo::world::World World() { return *nanommo::ReadWorld(NANOMMO_CONTENT); }

// What ParseWorld says of the world file with a change made to it, or an
// empty message when it takes it.
std::string Refusal(const std::function<void(nanommo::world::World&)>& change) {
  nanommo::world::World world = World();
  change(world);
  std::string text;
  EXPECT_TRUE(google::protobuf::TextFormat::PrintToString(world, &text));
  return std::string(nanommo::ParseWorld(text).status().message());
}

// A building of the Meadows' own, in its own text, in place of the file's.
void Only(nanommo::world::World& world, const std::string& text) {
  nanommo::world::Town& town = *world.mutable_lands(0)->mutable_town();
  town.clear_buildings();
  EXPECT_TRUE(google::protobuf::TextFormat::ParseFromString(
      text, town.add_buildings()));
}

// The Meadows' first building, as the client draws it, with its names given
// and its defaults filled in.
nanommo::world::Building First(const nanommo::world::World& world) {
  return nanommo::Filled(nanommo::LandOf(world, 0).town().buildings(0));
}

}  // namespace

TEST(Trees, TheSquaresFirWearsTheFilesDecorations) {
  const nanommo::world::Building fir = First(World());
  ASSERT_TRUE(fir.has_tree());
  ASSERT_TRUE(fir.tree().has_fir());
  EXPECT_FLOAT_EQ(fir.tree().fir().height(), 6.5f);
  EXPECT_EQ(fir.tree().fir().tiers(), 5u);
  ASSERT_EQ(fir.decorations_size(), 4);
  EXPECT_EQ(fir.decorations(0).name(), "fairy lights");
  EXPECT_EQ(fir.decorations(0).lights().colors_size(), 5);
  EXPECT_EQ(fir.decorations(2).star().color(), 0xF2C94CFFu);
  EXPECT_EQ(fir.decorations(3).presents().count(), 5u);
}

TEST(Trees, ATreesOwnPartsChangeWhatItsNamesGive) {
  nanommo::world::World world = World();
  Only(world,
       "x: 5 z: 5 tree { species: \"fir\" fir { height: 3 } } "
       "decorations { name: \"gold star\" star { size: 1 } } "
       "decorations { name: \"fairy lights\" lights { colors: 0xFFFFFFFF } } "
       "decorations { presents { count: 2 } }");
  const nanommo::world::Building fir = First(world);
  EXPECT_FLOAT_EQ(fir.tree().fir().height(), 3.0f);
  EXPECT_FLOAT_EQ(fir.tree().fir().radius(), 2.2f);
  EXPECT_FLOAT_EQ(fir.decorations(0).star().size(), 1.0f);
  EXPECT_EQ(fir.decorations(0).star().color(), 0xF2C94CFFu);
  ASSERT_EQ(fir.decorations(1).lights().colors_size(), 1);
  EXPECT_EQ(fir.decorations(1).lights().bulbs(), 2u);
  // A decoration of its own, without a name, takes the first of its kind.
  EXPECT_EQ(fir.decorations(2).presents().count(), 2u);
  EXPECT_EQ(fir.decorations(2).presents().paper_size(), 4);
}

TEST(Trees, ABroadleafStandsOnItsTrunkAndAFirUnderItsBoughs) {
  nanommo::world::World world = World();
  Only(world, "x: 6 z: 6 tree { species: \"broadleaf\" }");
  const nanommo::world::Building broadleaf = First(world);
  ASSERT_TRUE(broadleaf.tree().has_broadleaf());
  const nanommo::world::Town& town = nanommo::LandOf(world, 0).town();
  const float trunk = nanommo::FootprintsOf(broadleaf, town)[0].half_x;
  Only(world, "x: 6 z: 6 tree { species: \"fir\" }");
  const float boughs = nanommo::FootprintsOf(First(world), town)[0].half_x;
  EXPECT_LT(trunk, 1.0f);
  EXPECT_FLOAT_EQ(boughs, 0.75f * 2.2f);
}

TEST(Trees, RefusesNamesThatArentInTheFile) {
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 5 z: 5 tree { species: \"fir\" }");
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 5 z: 5 tree { species: \"palm\" }");
            }),
            "Meadows's building at 5, 5 is of the species \"palm\", which "
            "isn't in the file");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world,
                   "x: 5 z: 5 tree { species: \"fir\" broadleaf { height: 4 } "
                   "}");
            }),
            "Meadows's building at 5, 5 gives a shape of a broad-leaved "
            "tree, where its species, fir, is a fir");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 5 z: 5 well {} decorations { name: \"tinsel\" }");
            }),
            "Meadows's building at 5, 5 wears \"tinsel\", which isn't a "
            "decoration in the file");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world,
                   "x: 5 z: 5 well {} decorations { name: \"gold star\" "
                   "presents {} }");
            }),
            "Meadows's building at 5, 5 wears gold star as presents, where "
            "it is a star");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_lands(0)->mutable_wild(1)->set_species("pine");
            }),
            "Meadows's wild pine is of the species \"pine\", which "
            "isn't in the file");
}

TEST(Trees, HangsLightsAndBaublesOnAFirAlone) {
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world,
                   "x: 5 z: 5 well {} decorations { name: \"gold star\" } "
                   "decorations { name: \"presents\" }");
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world,
                   "x: 5 z: 5 well {} decorations { name: \"fairy lights\" }");
            }),
            "Meadows's well at 5, 5 wears lights, which hang on a fir's "
            "boughs");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world,
                   "x: 5 z: 5 tree { species: \"broadleaf\" } "
                   "decorations { name: \"baubles\" }");
            }),
            "Meadows's tree at 5, 5 wears baubles, which hang on a fir's "
            "boughs");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world,
                   "x: 5 z: 5 tree { species: \"fir\" } "
                   "decorations { name: \"gold star\" } decorations { star {} "
                   "}");
            }),
            "Meadows's tree at 5, 5 wears a star twice, where it can wear "
            "one of each kind");
}

TEST(Trees, RefusesSpeciesAndDecorationsThatCantGrow) {
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_species(1)->mutable_fir()->set_tiers(12);
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_species(1)->mutable_fir()->set_tiers(13);
            }),
            "the species fir has 13 tiers, where its kind has 2 to 12");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_species(1)->mutable_fir()->set_bare(7.0f);
            }),
            "the species fir has a bare trunk of 7 m, which needs to be from "
            "0 to below its height, 6.5 m");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_species(1)->set_name("broadleaf");
            }),
            "a species has the name \"broadleaf\", which is empty or "
            "another's");
  EXPECT_EQ(Refusal([](auto& world) { world.mutable_species(1)->clear_fir(); }),
            "the species fir is of no shape, where it needs one, a fir or a "
            "broadleaf");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_decorations(1)->mutable_lights()->set_bulbs(5);
            }),
            "the decoration fairy lights has 5 bulbs, where its kind has 1 "
            "to 4");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_lands(0)->mutable_wild(1)->set_weight(0);
            }),
            "Meadows's wild fir has a weight of 0, which needs to be more");
  // A wild one's own parts are checked as a tree's are.
  EXPECT_EQ(
      Refusal([](auto& world) {
        world.mutable_lands(0)->mutable_wild(1)->mutable_fir()->set_boughs(3);
      }),
      "Meadows's wild fir has 3 boughs, where its kind has 4 to 16");
}
