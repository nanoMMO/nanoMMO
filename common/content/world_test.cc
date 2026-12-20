#include "common/content/world.h"

#include <cstdint>
#include <functional>
#include <map>
#include <string>

#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

nanommo::world::World World() { return *nanommo::ReadWorld(NANOMMO_CONTENT); }

// What ParseWorld says of the world file with a change made to it.
std::string Refusal(const std::function<void(nanommo::world::World&)>& change) {
  nanommo::world::World world = World();
  change(world);
  std::string text;
  EXPECT_TRUE(google::protobuf::TextFormat::PrintToString(world, &text));
  return std::string(nanommo::ParseWorld(text).status().message());
}

nanommo::world::Land& Meadows(nanommo::world::World& world) {
  return *world.mutable_lands(0);
}

}  // namespace

TEST(World, ReadsEachLandWithTheDefaultsWhereItIsSilent) {
  const nanommo::world::World world = World();
  ASSERT_EQ(world.lands_size(), 4);

  const nanommo::IslandShape meadows = nanommo::ShapeOf(world, 0);
  EXPECT_FLOAT_EQ(meadows.wading, 0.4f);
  EXPECT_FLOAT_EQ(meadows.clearing, 33.0f);
  EXPECT_FLOAT_EQ(nanommo::ShapeOf(world, 1).clearing, 16.0f);
  EXPECT_FLOAT_EQ(meadows.islet, 80.0f);
  EXPECT_FLOAT_EQ(meadows.lake.across, 26.0f);
  EXPECT_FLOAT_EQ(meadows.lake.bed, -2.8f);
  EXPECT_FLOAT_EQ(meadows.old_wood.across, 120.0f);
  EXPECT_FLOAT_EQ(meadows.town.radius, 28.0f);
  EXPECT_FLOAT_EQ(meadows.town.way_in, 6.0f);
  EXPECT_FLOAT_EQ(meadows.trees.giant_size.smallest, 3.5f);
  EXPECT_FLOAT_EQ(meadows.rocks.spacing, 4.0f);
  EXPECT_EQ(nanommo::LandOf(world, 0).town().campfires_size(), 4);
  EXPECT_TRUE(nanommo::LandOf(world, 0).town().has_palisade());

  // A wading depth of 0 is the land's own, and isn't the default's.
  const nanommo::IslandShape ashlands = nanommo::ShapeOf(world, 1);
  EXPECT_FLOAT_EQ(ashlands.wading, 0.0f);
  EXPECT_FLOAT_EQ(ashlands.stretch, 1.0f);
  EXPECT_FLOAT_EQ(ashlands.cone, 42.0f);
  EXPECT_FLOAT_EQ(ashlands.town.radius, 0.0f);
  EXPECT_FLOAT_EQ(nanommo::ShapeOf(world, 2).stretch, 1.6f);
  EXPECT_FLOAT_EQ(nanommo::ShapeOf(world, nanommo::BattleLand()).clearing,
                  56.0f);

  // The plain island has the defaults' trees and rocks alone.
  const nanommo::IslandShape plain = nanommo::PlainShape(world);
  EXPECT_FLOAT_EQ(plain.clearing, 16.0f);
  EXPECT_FLOAT_EQ(plain.warp, 0.0f);
  EXPECT_FLOAT_EQ(plain.town.radius, 0.0f);
  EXPECT_FLOAT_EQ(plain.trees.tall, 0.08f);
}

TEST(World, TakesALandsOwnPartWhole) {
  nanommo::world::World world = World();
  // Trees of the Meadows' own, which leave out the giants.
  nanommo::world::Trees& trees = *Meadows(world).mutable_trees();
  trees.set_tall(0.5f);
  trees.mutable_size()->set_smallest(1.0f);
  const nanommo::IslandShape meadows = nanommo::ShapeOf(world, 0);
  EXPECT_FLOAT_EQ(meadows.trees.tall, 0.5f);
  EXPECT_FLOAT_EQ(meadows.trees.giants, 0.0f);
  EXPECT_FLOAT_EQ(meadows.trees.size.spread, 0.0f);
  EXPECT_FLOAT_EQ(nanommo::ShapeOf(world, 1).trees.tall, 0.08f);
}

TEST(World, RefusesLandsThatDontAddUp) {
  EXPECT_EQ(
      Refusal([](auto& world) { world.add_lands()->set_name("Atlantis"); }),
      "Atlantis has a biome \"\" that isn't in the file");
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::Land& crypt = *world.add_lands();
              crypt.set_name("Crypt");
              crypt.set_biome("crypt");
            }),
            "a land has the name \"Crypt\", which is empty or another's");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_defaults()->set_name("Meadows");
            }),
            "the defaults are for all lands' islands, without a name, seed, "
            "kind, biome, gates or minimap");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_defaults()->set_minimap(false);
            }),
            "the defaults are for all lands' islands, without a name, seed, "
            "kind, biome, gates or minimap");
  EXPECT_EQ(Refusal([](auto& world) { Meadows(world).set_dungeon(true); }),
            "the first land, Meadows, is where new players start, which a "
            "dungeon or the battle land can't be");
  EXPECT_EQ(
      Refusal([](auto& world) { world.mutable_lands(1)->set_battle(true); }),
      "the factions need one land to fight in, and the world has 2");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_lands(1)->mutable_gates()->Clear();
            }),
            "Meadows's gate to Ashlands has no gate back from there");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_gates(0)->set_to("Marsh");
            }),
            "Meadows has a gate to \"Marsh\", which isn't another land in the "
            "file");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_lands(2)->mutable_gates()->Clear();
              Meadows(world).mutable_gates()->RemoveLast();
            }),
            "Crypt is a dungeon without a gate, which is its way out");
}

TEST(World, RefusesBiomesThatDontAddUp) {
  EXPECT_EQ(
      Refusal([](auto& world) { world.mutable_lands(1)->set_biome("tundra"); }),
      "Ashlands has a biome \"tundra\" that isn't in the file");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_biomes(1)->set_name("meadows");
            }),
            "a biome has the name \"meadows\", which is empty or another's");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_biomes(0)->mutable_day()->add_horizon(1.0f);
            }),
            "the meadows biome's day sky has 4 numbers for its horizon, where "
            "a colour has three");
  EXPECT_EQ(Refusal([](auto& world) { world.mutable_biomes(0)->clear_dusk(); }),
            "the meadows biome needs a dawn, a dusk and a night for its day to "
            "turn, or none of them");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_biomes(0)->mutable_night()->set_fog_far(1.0f);
            }),
            "the meadows biome's night sky has fog from 25 to 1 m, which needs "
            "to go out from 0 or more");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_biomes(0)->mutable_chord()->RemoveLast();
            }),
            "the meadows biome's chord needs three notes, in hertz");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_biomes(0)->mutable_weather(0)->set_weight(0);
            }),
            "the meadows biome needs a weather, each with a weight above 0");
}

TEST(World, RefusesSizesBelowZero) {
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_lake()->set_across(-3.0f);
            }),
            "Meadows has a lake.across of -3, which is below zero");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_defaults()->mutable_rocks()->set_spacing(-4.0f);
            }),
            "Meadows has a rocks.spacing of -4, which is below zero");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_channels(0)->set_banks(-1.0f);
            }),
            "Meadows has a channels.banks of -1, which is below zero");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_lands(2)->mutable_coast()->set_stretch(0.0f);
            }),
            "Crypt has a coast stretched by 0, which needs to be more, or "
            "left out for a round island");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_old_wood()->set_tall(0.97f);
            }),
            "Meadows has more than all of its trees growing tall or into "
            "giants");
}

TEST(World, RefusesAChannelWithBanksOfZero) {
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_channels(0)->set_banks(0.0f);
            }),
            "Meadows has a channels.banks of 0, which needs to be above zero");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_channels(0)->set_banks(0.5f);
            }),
            "");
}

TEST(World, RefusesAChannelRouteWithALegOfNoLength) {
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::Channel& river =
                  *Meadows(world).mutable_channels(0);
              *river.mutable_route(1) = river.route(0);
            }),
            "Meadows has a channels.route with two places in a row at -24, "
            "-235, which leaves a leg of no length");
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::Channel& river =
                  *Meadows(world).mutable_channels(0);
              *river.mutable_route(1) = river.route(0);
              river.mutable_route(1)->set_x(-23.0f);
            }),
            "");
}

TEST(World, RefusesATownOverItsLakeOrAGate) {
  // The lake's beach 24.75 m out, inside the wall's furthest bulge.
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_lake()->set_out(40.0f);
            }),
            "Meadows's town, out to 33.04 m, runs into its lake, from 24.75 m "
            "out");
  // A smaller town, whose wall runs past the gate to the Ashlands, 10 m out.
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_town()->set_radius(14.0f);
              Meadows(world).mutable_town()->clear_campfires();
              Meadows(world).mutable_town()->clear_buildings();
            }),
            "Meadows's town wall, from 11.48 to 16.52 m out, runs across its "
            "gate at 0, -10");
}

TEST(World, RefusesCampfiresOutsideTheTownOrInTheLake) {
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::Place& fire =
                  *Meadows(world).mutable_town()->add_campfires();
              fire.set_x(24.0f);
            }),
            "Meadows has a campfire at 24, 0, outside its town");
  // With the lake nearer, though the town would then run into it.
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_lake()->set_out(36.0f);
              nanommo::world::Place& fire =
                  *Meadows(world).mutable_town()->add_campfires();
              fire.set_z(22.0f);
            }),
            "Meadows has a campfire at 0, 22, where its lake can be");
  // The Ashlands have no town to have a campfire in.
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::Place& fire =
                  *world.mutable_lands(1)->mutable_town()->add_campfires();
              fire.set_x(1.0f);
              fire.set_z(1.0f);
            }),
            "Ashlands has a campfire at 1, 1, outside its town");
}

TEST(World, RefusesAFallWiderThanItsPoolOrOverTheMiddleOrTheLake) {
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_falls(0)->set_pool(4.0f);
            }),
            "Meadows has a fall at -33, -117, 4 m wide, into a pool 4 m "
            "across, which needs to be wider");
  // Its twin, a little wider than the stream.
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_falls(0)->set_pool(4.5f);
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_falls(0)->set_x(-30.0f);
              Meadows(world).mutable_falls(0)->set_z(0.0f);
            }),
            "Meadows has a fall at -30, 0, whose hill and pool reach 16.5529 m "
            "from it, into the middle out to 33.04 m");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_falls(0)->set_x(60.0f);
              Meadows(world).mutable_falls(0)->set_z(0.0f);
            }),
            "Meadows has a fall at 60, 0, whose hill and pool reach 16.5529 m "
            "from it, to where its lake can be");
}

TEST(World, IsInTheClientsHash) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  // What a biome's water gives is the server's alone, and its fish are drawn.
  content.world.mutable_biomes(0)->mutable_catches(0)->set_weight(1);
  EXPECT_EQ(nanommo::ClientHash(content), hash);
  content.world.mutable_biomes(0)->mutable_shoals()->set_count(1);
  EXPECT_NE(nanommo::ClientHash(content), hash);
  content = *nanommo::ReadContent(NANOMMO_CONTENT);
  content.world.mutable_lands(0)->mutable_town()->set_radius(20.0f);
  EXPECT_NE(nanommo::ClientHash(content), hash);
}

TEST(World, GivesEachBiomeItsShoalsAndCatches) {
  const nanommo::world::World world = World();
  std::map<std::string, nanommo::world::Biome> biomes;
  for (const nanommo::world::Biome& biome : world.biomes()) {
    biomes[biome.name()] = biome;
  }
  EXPECT_EQ(biomes.at("meadows").shoals().count(), 40);
  EXPECT_EQ(biomes.at("meadows").shoals().colors_size(), 3);
  EXPECT_EQ(biomes.at("meadows").shoals().colors(0), 0x3A4E4AFFu);
  EXPECT_EQ(biomes.at("campus").shoals().count(), 24);
  // No fish swim in the lava or the ooze.
  EXPECT_TRUE(biomes.at("ashlands").shoals().colors().empty());
  EXPECT_TRUE(biomes.at("crypt").shoals().colors().empty());

  // The Meadows give more as a player's level in fishing goes up.
  const nanommo::world::Biome& meadows = biomes.at("meadows");
  ASSERT_EQ(meadows.catches_size(), 3);
  for (int i = 0; i < meadows.catches_size(); ++i) {
    EXPECT_EQ(meadows.catches(i).level(), static_cast<uint32_t>(i + 1));
    EXPECT_GT(meadows.catches(i).weight(), 0u);
    EXPECT_GT(meadows.catches(i).experience(), 0u);
  }
  EXPECT_EQ(biomes.at("ashlands").catches_size(), 1);
  EXPECT_EQ(biomes.at("crypt").catches_size(), 1);
  EXPECT_TRUE(biomes.at("campus").catches().empty());
}

TEST(World, ShapesAWorldWithoutAFileWithTheCodesNumbers) {
  // A test or tool without a world file gets the island the code had before
  // the file held its numbers.
  const nanommo::IslandShape plain;
  const nanommo::IslandShape shape =
      nanommo::ShapeOf(nanommo::world::World(), 0);
  EXPECT_EQ(shape.relief.hill_scale, plain.relief.hill_scale);
  EXPECT_EQ(shape.relief.peak_scale, plain.relief.peak_scale);
  EXPECT_EQ(shape.relief.sea_floor, plain.relief.sea_floor);
  EXPECT_EQ(shape.causeway.width, plain.causeway.width);
  EXPECT_EQ(shape.clearing_fade, plain.clearing_fade);
  EXPECT_EQ(shape.clearing_flat, plain.clearing_flat);
  EXPECT_EQ(shape.trees.lowest, plain.trees.lowest);
  EXPECT_EQ(shape.trees.highest, plain.trees.highest);
  // And the world file's own numbers where it has them.
  nanommo::world::World world = World();
  world.mutable_defaults()->mutable_relief()->set_hill_scale(45.0f);
  EXPECT_EQ(nanommo::ShapeOf(world, 0).relief.hill_scale, 45.0f);
}
