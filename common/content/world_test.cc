#include "common/content/world.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"
#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "common/content/buildings.h"
#include "common/content/content.h"
#include "common/terrain/bridges.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {
nanommo::world::World World() { return *nanommo::ReadWorld(NANOMMO_CONTENT); }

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

using google::protobuf::Message;
using Places = std::function<void(const std::string& field, nanommo::Place,
                                  nanommo::Place)>;

/// Calls `check` for each message inside of `one` that has an x and a z, with
/// those of the same message in `other`. Doesn't look into a castle, whose
/// parts are from the castle's center.
void EachPlace(const std::string& name, const Message& one,
               const Message& other, const Places& check) {
  const auto* type = one.GetDescriptor();
  const auto* reflection = one.GetReflection();
  const auto* x = type->FindFieldByName("x");
  const auto* z = type->FindFieldByName("z");
  if (x != nullptr && z != nullptr && type->name() != "Direction") {
    check(
        name,
        {.x = reflection->GetFloat(one, x), .z = reflection->GetFloat(one, z)},
        {.x = reflection->GetFloat(other, x),
         .z = reflection->GetFloat(other, z)});
  }
  if (name == "castle") {
    return;
  }
  for (int f = 0; f < type->field_count(); ++f) {
    const google::protobuf::FieldDescriptor* field = type->field(f);
    const std::string inside(field->name());
    if (field->message_type() == nullptr) {
      continue;
    }
    if (field->is_repeated()) {
      for (int k = 0; k < reflection->FieldSize(one, field); ++k) {
        EachPlace(inside, reflection->GetRepeatedMessage(one, field, k),
                  reflection->GetRepeatedMessage(other, field, k), check);
      }
    } else if (reflection->HasField(one, field)) {
      EachPlace(inside, reflection->GetMessage(one, field),
                reflection->GetMessage(other, field), check);
    }
  }
}

}  // namespace

TEST(World, ReadsEachLandWithTheDefaultsWhereItIsSilent) {
  const nanommo::world::World world = World();
  ASSERT_EQ(world.lands_size(), 5);

  const nanommo::IslandShape meadows = nanommo::ShapeOf(world, 0);
  EXPECT_FLOAT_EQ(meadows.wading, 0.4f);
  EXPECT_FLOAT_EQ(meadows.clearing, 42.0f);
  EXPECT_FLOAT_EQ(nanommo::ShapeOf(world, 1).clearing, 16.0f);
  EXPECT_FLOAT_EQ(meadows.lake.across, 28.0f);
  EXPECT_FLOAT_EQ(meadows.lake.bed, -2.8f);
  EXPECT_FLOAT_EQ(meadows.old_wood.across, 120.0f);
  EXPECT_FLOAT_EQ(meadows.town.radius, 39.0f);
  EXPECT_FLOAT_EQ(meadows.town.way_in, 6.0f);
  EXPECT_FLOAT_EQ(meadows.trees.giant_size.smallest, 3.5f);
  EXPECT_FLOAT_EQ(meadows.rocks.spacing, 4.0f);
  EXPECT_EQ(nanommo::LandOf(world, 0).town().campfires_size(), 4);
  EXPECT_TRUE(nanommo::LandOf(world, 0).town().has_stone_wall());

  const nanommo::IslandShape ashlands = nanommo::ShapeOf(world, 1);
  EXPECT_FLOAT_EQ(ashlands.wading, 0.0f);
  EXPECT_FLOAT_EQ(ashlands.stretch, 1.0f);
  EXPECT_FLOAT_EQ(ashlands.cone, 42.0f);
  EXPECT_FLOAT_EQ(ashlands.town.radius, 0.0f);
  EXPECT_FALSE(nanommo::ShapeOf(world, 2).storeys.empty());
  EXPECT_FLOAT_EQ(nanommo::ShapeOf(world, nanommo::BattleLand()).clearing,
                  140.0f);

  const nanommo::IslandShape plain = nanommo::PlainShape(world);
  EXPECT_FLOAT_EQ(plain.clearing, 16.0f);
  EXPECT_FLOAT_EQ(plain.warp, 0.0f);
  EXPECT_FLOAT_EQ(plain.town.radius, 0.0f);
  EXPECT_FLOAT_EQ(plain.trees.tall, 0.08f);
}

TEST(World, TakesALandsOwnPartWhole) {
  nanommo::world::World world = World();
  nanommo::world::Trees& trees = *Meadows(world).mutable_trees();
  trees.set_tall(0.5f);
  trees.mutable_size()->set_smallest(1.0f);
  const nanommo::IslandShape meadows = nanommo::ShapeOf(world, 0);
  EXPECT_FLOAT_EQ(meadows.trees.tall, 0.5f);
  EXPECT_FLOAT_EQ(meadows.trees.giants, 0.0f);
  EXPECT_FLOAT_EQ(meadows.trees.size.spread, 0.0f);
  EXPECT_FLOAT_EQ(nanommo::ShapeOf(world, 2).trees.tall, 0.08f);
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
            "kind, biome, gates, crossing or minimap");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_defaults()->set_minimap(false);
            }),
            "the defaults are for all lands' islands, without a name, seed, "
            "kind, biome, gates, crossing or minimap");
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
              world.mutable_biomes(1)->mutable_magic()->clear_shade();
            }),
            "the ashlands biome's magic needs the colors of the strands, shade "
            "and sparks, for the gate from Meadows");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_lands(2)->mutable_gates()->Clear();
              Meadows(world).mutable_gates()->DeleteSubrange(1, 1);
            }),
            "Crypt is a dungeon without a gate, which is the way out");
  EXPECT_EQ(Refusal([](auto& world) { Meadows(world).set_open_s(60); }),
            "Meadows has an open_s, which only a dungeon can have");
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
            "the meadows biome's day sky has 4 numbers for the horizon, where "
            "a colour has three");
  EXPECT_EQ(
      Refusal([](auto& world) {
        world.mutable_biomes(0)->mutable_day()->mutable_inks()->add_paper(1.0f);
      }),
      "the meadows biome's day sky has 4 numbers for the paper ink, "
      "where a colour has three");
  EXPECT_EQ(
      Refusal([](auto& world) {
        world.mutable_biomes(0)->mutable_night()->mutable_inks()->clear_key();
      }),
      "the meadows biome's night sky has 0 numbers for the key ink, "
      "where a colour has three");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_biomes(0)->mutable_hues()->clear_sky();
            }),
            "the meadows biome's set of hues has 0 numbers for the sky ink, "
            "where a colour has three");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_biomes(0)->mutable_day()->set_lamps(1.5f);
            }),
            "the meadows biome's day sky has lamps of 1.5, which go from 0 to "
            "1");
  EXPECT_EQ(Refusal([](auto& world) { world.mutable_biomes(0)->clear_dusk(); }),
            "the meadows biome needs a dawn, a dusk and a night for the day to "
            "turn, or none of them");
  EXPECT_EQ(Refusal([](auto& world) {
              world.mutable_biomes(0)->mutable_night()->set_fog_far(1.0f);
            }),
            "the meadows biome's night sky has fog from 60 to 1 m, which needs "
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

TEST(World, RefusesLightThatDoesntAddUp) {
  const auto biome = [](auto& world) -> auto& {
    return *world.mutable_biomes(0);
  };
  EXPECT_EQ(Refusal([&](auto& world) {
              nanommo::world::Aurora& aurora = *biome(world).mutable_aurora();
              aurora.mutable_low()->Add(0.2f);
              aurora.mutable_low()->Add(0.9f);
              aurora.mutable_low()->Add(0.5f);
              aurora.set_strength(0.5f);
            }),
            "");
  EXPECT_EQ(Refusal([&](auto& world) {
              biome(world).mutable_aurora()->set_strength(0.5f);
            }),
            "the meadows biome's aurora needs a low color and a strength "
            "above 0");
  EXPECT_EQ(Refusal([&](auto& world) {
              biome(world).mutable_glow()->mutable_under()->Add(0.4f);
            }),
            "the meadows biome has 1 numbers for the glow.under, where a "
            "color has three");
  EXPECT_EQ(Refusal([&](auto& world) {
              biome(world).mutable_night_grade()->mutable_gain()->Add(1.0f);
            }),
            "the meadows biome has 4 numbers for the night_grade.gain, where "
            "a color has three");
  EXPECT_EQ(Refusal([&](auto& world) {
              biome(world).mutable_grade()->set_contrast(1.0f);
            }),
            "");
  EXPECT_EQ(Refusal([&](auto& world) {
              biome(world).mutable_grade()->set_contrast(1.5f);
            }),
            "the meadows biome has a grade.contrast of 1.5, which goes from 0 "
            "to 1");
}

TEST(World, RefusesGrassThatDoesntAddUp) {
  const auto turf = [](auto& world) -> auto& {
    return *world.mutable_biomes(0)->mutable_turf();
  };
  EXPECT_EQ(Refusal([&](auto& world) { turf(world).set_cover(1.5f); }),
            "the meadows biome's turf has a cover of 1.5, which goes from 0 "
            "to 1");
  EXPECT_EQ(Refusal([&](auto& world) {
              turf(world).mutable_heads()->set_share(-1.0f);
            }),
            "the meadows biome's turf has a heads.share of -1, which goes "
            "from 0 to 1");
  EXPECT_EQ(Refusal([&](auto& world) {
              turf(world).mutable_tall_size()->set_spread(4.0f);
              turf(world).mutable_tall_size()->set_smallest(1.0f);
            }),
            "the meadows biome's turf has blades of a tall_size from 1 to 5 "
            "m, which needs to be above 0 and up to 3");
  EXPECT_EQ(Refusal([&](auto& world) { turf(world).set_width(0.0f); }),
            "the meadows biome's turf has blades 0 m wide, which needs to be "
            "above 0");
  EXPECT_EQ(Refusal([&](auto& world) { turf(world).set_patch(0.0f); }),
            "the meadows biome's turf has patches 0 m across, which needs to "
            "be above 0");
  EXPECT_EQ(Refusal([&](auto& world) { turf(world).set_highest(0.5f); }),
            "the meadows biome's turf grows from 0.6 to 0.5 m over the sea, "
            "which needs to go up");
  EXPECT_EQ(Refusal([&](auto& world) { turf(world).clear_tips(); }),
            "the meadows biome's turf has 0 colors of tips, from 1 to 3");
  EXPECT_EQ(
      Refusal([&](auto& world) { turf(world).mutable_heads()->add_colors(1); }),
      "the meadows biome's turf has 4 colors of heads, from 1 to 3");
  EXPECT_EQ(Refusal([&](auto& world) {
              turf(world).mutable_heads()->set_size(0.0f);
            }),
            "the meadows biome's turf has heads 0 m across with a glow of 0, "
            "which need a size above 0 and a glow of 0 or more");
}

TEST(World, RefusesPasturesThatDontAddUp) {
  const auto pasture = [](auto& world) -> auto& {
    nanommo::world::Pasture& added = *Meadows(world).add_pastures();
    added.set_x(5.0f);
    added.set_across(20.0f);
    added.set_grass(nanommo::world::Pasture::TALL);
    return added;
  };
  EXPECT_EQ(Refusal([&](auto& world) { pasture(world); }), "");
  EXPECT_EQ(Refusal([&](auto& world) { pasture(world).clear_grass(); }),
            "Meadows has a pasture at 5, 0, whose grass is BARE, LOW or TALL");
  EXPECT_EQ(Refusal([&](auto& world) { pasture(world).clear_across(); }),
            "Meadows has a pasture at 5, 0, 0 m across, which needs to be "
            "above 0");
  EXPECT_EQ(Refusal([&](auto& world) {
              pasture(world);
              world.mutable_biomes(0)->clear_turf();
            }),
            "Meadows has a pasture at 5, 0, while the meadows biome has no "
            "turf to grow there");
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
            "Meadows has more than all of the trees growing tall or into "
            "giants");
}

TEST(World, SwimsByTheDefaultsAndBurnsInTheAshlandsAlone) {
  const nanommo::world::World world = World();
  for (int land = 0; land < world.lands_size(); ++land) {
    const nanommo::SwimRules liquid = nanommo::ShapeOf(world, land).liquid;
    EXPECT_FLOAT_EQ(liquid.floats, 1.3f);
    EXPECT_EQ(liquid.lava(), world.lands(land).name() == "Ashlands");
  }
  EXPECT_LT(nanommo::ShapeOf(world, 1).liquid.pace,
            nanommo::ShapeOf(world, 0).liquid.pace);
}

TEST(World, JumpsByTheDefaultsInAllLands) {
  const nanommo::world::World world = World();
  for (int land = 0; land < world.lands_size(); ++land) {
    const nanommo::JumpRules jump = nanommo::ShapeOf(world, land).jump;
    EXPECT_GT(jump.height, 0.0f);
    EXPECT_LE(jump.height, 2.0f);
    EXPECT_GT(jump.falling, jump.rising);
  }
}

TEST(World, FliesInTheLandsWithACeiling) {
  const nanommo::world::World world = World();
  for (int land = 0; land < world.lands_size(); ++land) {
    const nanommo::FlightRules flight = nanommo::ShapeOf(world, land).flight;
    const std::string& name = world.lands(land).name();
    EXPECT_EQ(flight.ceiling > 0.0f,
              name != "Campus Martius" && name != "Crypt")
        << name;
    EXPECT_GT(flight.lifting, 0.0f) << name;
  }
}

TEST(World, RefusesAFlightWithoutAForce) {
  const auto refusal = [](float lifting) {
    return Refusal([lifting](nanommo::world::World& world) {
      nanommo::world::Flight& flight = *Meadows(world).mutable_flight();
      flight = world.defaults().flight();
      flight.set_lifting(lifting);
    });
  };
  EXPECT_EQ(refusal(16.0f), "");
  EXPECT_EQ(refusal(0.0f),
            "Meadows has a flight.lifting of 0, which needs to be above 0");
}

TEST(World, RefusesAJumpThatClearsWallsOrNeverEnds) {
  const auto refusal = [](const auto& change) {
    return Refusal([&change](nanommo::world::World& world) {
      nanommo::world::Jump& jump = *Meadows(world).mutable_jump();
      jump = world.defaults().jump();
      change(jump);
    });
  };
  EXPECT_EQ(refusal([](auto&) {}), "");
  EXPECT_EQ(refusal([](auto& jump) { jump.set_height(2.5f); }),
            "Meadows has a jump.height of 2.5 m, which needs to be above 0 and "
            "at most 2");
  EXPECT_EQ(refusal([](auto& jump) { jump.set_falling(0.0f); }),
            "Meadows has a jump.rising, falling or fastest_fall of 0, which "
            "would never end");
  EXPECT_EQ(refusal([](auto& jump) { jump.set_let_go(0.5f); }),
            "Meadows has a jump.let_go of 0.5, which needs to be at least 1");
}

TEST(World, DashesByTheDefaultsAndRefusesOneTooFastToFollow) {
  const nanommo::world::World world = World();
  for (int land = 0; land < world.lands_size(); ++land) {
    EXPECT_GT(nanommo::ShapeOf(world, land).dash.distance, 0.0f);
  }
  const auto refusal = [](const auto& change) {
    return Refusal([&change](nanommo::world::World& world) {
      nanommo::world::Dash& dash = *Meadows(world).mutable_dash();
      dash = world.defaults().dash();
      change(dash);
    });
  };
  EXPECT_EQ(refusal([](auto&) {}), "");
  EXPECT_EQ(refusal([](auto& dash) { dash.set_distance(6.0f); }),
            "Meadows has a dash of 6 m in 0.22 s, which needs both above 0 and "
            "a start of at most 50 m/s, twice the mean");
  EXPECT_EQ(refusal([](auto& dash) { dash.set_cooldown(0.1f); }),
            "Meadows has a dash.cooldown of 0.1, which needs to be at least as "
            "long as the dash");
}

TEST(World, RefusesALiquidThatDoesntAddUp) {
  const auto refusal = [](const auto& change) {
    return Refusal([&change](nanommo::world::World& world) {
      nanommo::world::Liquid& liquid = *Meadows(world).mutable_liquid();
      liquid = world.defaults().liquid();
      change(liquid);
    });
  };
  EXPECT_EQ(refusal([](auto&) {}), "");
  EXPECT_EQ(refusal([](auto& liquid) { liquid.set_floats(0.4f); }),
            "Meadows has a liquid.floats of 0.4, which needs to be deeper than "
            "the wading of 0.4");
  EXPECT_EQ(
      refusal([](auto& liquid) { liquid.set_pace(1.1f); }),
      "Meadows has a liquid.pace of 1.1, which needs to be above 0 and at "
      "most 1");
  EXPECT_EQ(
      refusal([](auto& liquid) { liquid.set_rise(0.0f); }),
      "Meadows has a liquid.dive, rise or buoyancy of 0, which would hold "
      "a swimmer");
  EXPECT_EQ(refusal([](auto& liquid) {
              liquid.mutable_current()->set_strongest(1.0f);
            }),
            "Meadows has a liquid.current of 1 from 40 m, which needs to be "
            "above 1 and to start inside the edge");
  EXPECT_EQ(refusal([](auto& liquid) {
              liquid.mutable_burn()->set_afloat(0.3f);
              liquid.mutable_burn()->set_dived(0.2f);
              liquid.mutable_burn()->set_lasts(3.0f);
            }),
            "Meadows has a liquid.burn that needs lasts above 0, afloat above "
            "0, and dived from there up to 1");
}

TEST(World, RefusesAChannelWithBanksOfZero) {
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_channels(0)->set_banks(0.0f);
            }),
            "Meadows has a channels.banks of 0, which needs to be above zero");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_channels(0)->set_banks(7.0f);
            }),
            "");
}

TEST(World, RefusesDunesWithoutAHeightOrADistance) {
  const auto dunes = [](float height, float apart) {
    return Refusal([&](auto& world) {
      nanommo::world::Dunes& dunes = *Meadows(world).mutable_dunes();
      dunes.set_height(height);
      dunes.set_apart(apart);
    });
  };
  EXPECT_EQ(dunes(8.0f, 40.0f), "");
  EXPECT_EQ(dunes(8.0f, 0.0f),
            "Meadows has dunes with a height of 8 and an apart of 0, which "
            "both need to be above zero");
  EXPECT_NE(dunes(0.0f, 40.0f), "");
}

TEST(World, RefusesAShareOfTheTreesOverOne) {
  const auto share = [](float share) {
    return Refusal(
        [&](auto& world) { Meadows(world).mutable_trees()->set_share(share); });
  };
  EXPECT_EQ(share(0.0f), "");
  EXPECT_EQ(share(1.0f), "");
  EXPECT_EQ(share(1.5f),
            "Meadows has a trees.share of 1.5, which isn't from 0 to 1");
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

TEST(World, RefusesBridgesThatDontAddUp) {
  const auto from = [](float x, float z) {
    nanommo::world::World world = World();
    for (int road = 0; road < Meadows(world).roads_size(); ++road) {
      const nanommo::world::Place& first =
          Meadows(world).roads(road).through(0);
      if (first.x() == x && first.z() == z) {
        return road;
      }
    }
    return -1;
  };
  const int east = from(39.0f, 0.0f);
  const int south = from(0.0f, 39.0f);
  const int west = from(-39.0f, 0.0f);
  ASSERT_GE(std::min({east, south, west}), 0);
  EXPECT_EQ(Refusal([](auto&) {}), "");
  EXPECT_EQ(Refusal([&](auto& world) {
              *Meadows(world).mutable_roads(east)->mutable_bridge() =
                  Meadows(world).roads(west).bridge();
            }),
            "Meadows has a road from 39, 0 with a bridge, which crosses no "
            "channel with a route");
  const auto refused = [](int road, const auto& change) {
    return Refusal(
        [&](auto& world) { change(*Meadows(world).mutable_roads(road)); });
  };
  const auto says = [](const std::string& refusal, const std::string& part) {
    return refusal.starts_with("Meadows has a bridge from ") &&
                   refusal.contains(part)
               ? testing::AssertionSuccess()
               : testing::AssertionFailure() << refusal;
  };
  EXPECT_TRUE(says(
      refused(west, [](auto& road) { road.mutable_bridge()->set_width(1.0f); }),
      "1 m wide"));
  EXPECT_TRUE(says(
      refused(south,
              [](auto& road) { road.mutable_bridge()->set_length(60.0f); }),
      "m long"));
  EXPECT_TRUE(says(
      refused(west,
              [](auto& road) { road.mutable_bridge()->set_length(46.0f); }),
      "the road ends on the way over"));
  EXPECT_TRUE(says(refused(west,
                           [](auto& road) {
                             road.mutable_through(1)->set_x(-55.0f);
                             road.mutable_through(1)->set_z(-6.0f);
                           }),
                   "the road leaves by"));
  EXPECT_TRUE(says(
      refused(west, [](auto& road) { road.mutable_bridge()->set_rise(4.0f); }),
      "which climbs"));
  EXPECT_TRUE(says(
      refused(west,
              [](auto& road) { road.mutable_bridge()->set_length(12.0f); }),
      "with an end"));
  EXPECT_TRUE(says(
      refused(west, [](auto& road) { road.mutable_bridge()->set_rise(0.2f); }),
      "over the water in the middle"));
  EXPECT_TRUE(says(refused(west,
                           [](auto& road) {
                             road.mutable_bridge()->set_length(26.0f);
                             road.mutable_through(2)->set_x(-80.0f);
                             road.mutable_through(2)->set_z(0.0f);
                           }),
                   "the wall of the town"));
  EXPECT_TRUE(says(Refusal([&](auto& world) {
                     const nanommo::world::Road twin =
                         Meadows(world).roads(west);
                     *Meadows(world).add_roads() = twin;
                   }),
                   "runs into another"));
}

TEST(World, CarriesTheMeadowsRoadsOverTheirRiver) {
  const nanommo::world::World world = World();
  const int land = nanommo::LandNamed("Meadows");
  for (const uint32_t seed : {1u, 2u, 7u}) {
    const nanommo::Terrain terrain(seed + nanommo::Lands()[land].seed,
                                   nanommo::ShapeOf(world, land));
    ASSERT_EQ(terrain.bridges().size(), 3u);
    for (const nanommo::Bridge& bridge : terrain.bridges()) {
      const auto place = [&](float along) {
        const auto [x, z] = bridge.At(along, 0.0f);
        return nanommo::Position{.x = x, .z = z};
      };
      for (const bool back : {false, true}) {
        nanommo::Position at = place(back ? bridge.length() + 1.5f : -1.5f);
        ASSERT_TRUE(terrain.Walkable(at)) << seed;
        for (float gone = -1.4f; gone < bridge.length() + 1.5f; gone += 0.1f) {
          nanommo::Position next = place(back ? bridge.length() - gone : gone);
          const std::optional<int> storey =
              terrain.Step(at, next.x.metres(), next.z.metres());
          ASSERT_TRUE(storey) << seed << " at " << gone;
          next.storey = *storey;
          EXPECT_LT(std::abs(terrain.Height(next) - terrain.Height(at)), 0.12f)
              << seed << " at " << gone;
          at = next;
        }
        EXPECT_EQ(at.storey, 0);
      }
    }
  }
}

TEST(World, RefusesLiliesWithoutColorsOrOfTheWrongSize) {
  const auto lilies = [](auto& world) -> nanommo::world::Lilies& {
    return *Meadows(world).mutable_lake()->mutable_lilies();
  };
  EXPECT_EQ(Refusal([&](auto& world) { lilies(world).clear_colors(); }),
            "Meadows has lake.lilies without colors, which need at least one");
  EXPECT_EQ(Refusal([&](auto& world) {
              lilies(world).set_smallest(0.3f);
              lilies(world).set_largest(0.1f);
            }),
            "Meadows has lake.lilies from 0.3 to 0.1 m across, which needs to "
            "start above 0 and go up");
  EXPECT_EQ(Refusal([&](auto& world) { lilies(world).set_blooming(1.5f); }),
            "Meadows has lake.lilies with a blooming of 1.5, which is a share "
            "up to 1");
  EXPECT_EQ(Refusal([&](auto& world) { lilies(world).clear_petals(); }),
            "Meadows has lake.lilies in bloom without petals, which need a "
            "color");
}

TEST(World, RefusesATownOverItsLakeOrAGate) {
  EXPECT_EQ(
      Refusal([](auto& world) {
        Meadows(world).mutable_town()->clear_campfires();
        Meadows(world).mutable_lake()->set_out(40.0f);
      }),
      "Meadows's town, out to 51.4806 m, runs into the lake, from 23.75 m out");
  EXPECT_EQ(
      Refusal([](auto& world) {
        Meadows(world).mutable_town()->set_radius(14.0f);
        Meadows(world).mutable_town()->clear_corners();
        Meadows(world).mutable_town()->clear_campfires();
        Meadows(world).mutable_town()->clear_buildings();
        Meadows(world).clear_crossing();
        nanommo::world::Gate& gate = *Meadows(world).mutable_gates(0);
        gate.set_x(0.0f);
        gate.set_z(-10.0f);
        for (nanommo::world::Gate& each : *Meadows(world).mutable_gates()) {
          each.clear_mark();
          each.clear_inlay();
        }
      }),
      "Meadows's town wall, from 13.02 to 14.98 m out, runs across the gate "
      "at 0, -10");
}

TEST(World, RefusesATownWithCornersThatDontFitIt) {
  const auto corners = [](const std::vector<float>& radii) {
    return Refusal([&radii](auto& world) {
      Meadows(world).mutable_town()->mutable_corners()->Assign(radii.begin(),
                                                               radii.end());
    });
  };
  EXPECT_EQ(corners({17.0f, 23.0f, 19.0f, 26.0f}), "");
  EXPECT_EQ(corners({17.0f, 23.0f}),
            "Meadows's town has 2 corners, where a square wall has 4");
  EXPECT_EQ(corners({17.0f, 23.0f, 40.0f, 26.0f}),
            "Meadows's town has a corner with a radius of 40 m, which needs to "
            "be above 0 and up to that of the town, 39");
}

TEST(World, RefusesCampfiresOutsideTheTownOrInTheLake) {
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::Place& fire =
                  *Meadows(world).mutable_town()->add_campfires();
              fire.set_x(36.5f);
            }),
            "Meadows has a campfire at 36.5, 0, outside the town");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_lake()->set_out(36.0f);
              Meadows(world).mutable_town()->clear_campfires();
              nanommo::world::Place& fire =
                  *Meadows(world).mutable_town()->add_campfires();
              fire.set_z(22.0f);
            }),
            "Meadows has a campfire at 0, 22, where the lake can be");
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::Place& fire =
                  *world.mutable_lands(1)->mutable_town()->add_campfires();
              fire.set_x(1.0f);
              fire.set_z(1.0f);
            }),
            "Ashlands has a campfire at 1, 1, outside the town");
}

TEST(World, RefusesAFallWiderThanItsPoolOrOverTheMiddleOrTheLake) {
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_falls(0)->set_pool(4.0f);
            }),
            "Meadows has a fall at -33, -117, 4 m wide, into a pool 4 m "
            "across, which needs to be wider");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_falls(0)->set_pool(4.5f);
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Meadows(world).mutable_falls(0)->set_x(-30.0f);
              Meadows(world).mutable_falls(0)->set_z(0.0f);
            }),
            "Meadows has a fall at -30, 0, whose hill and pool reach 16.5529 m "
            "from it, into the middle out to 51.4806 m");
  EXPECT_EQ(
      Refusal([](auto& world) {
        Meadows(world).mutable_falls(0)->set_x(75.0f);
        Meadows(world).mutable_falls(0)->set_z(-20.0f);
      }),
      "Meadows has a fall at 75, -20, whose hill and pool reach 16.5529 m "
      "from it, to where the lake can be");
}

TEST(World, RefusesATerminalInItsTownOrOnItsSide) {
  const auto standing = [](float x, float lean, float sunk) {
    return Refusal([=](auto& world) {
      nanommo::world::Terminal& terminal = *Meadows(world).add_terminals();
      terminal.set_x(x);
      terminal.set_z(90.0f);
      terminal.set_lean(lean);
      terminal.set_sunk(sunk);
    });
  };
  EXPECT_EQ(standing(20.0f, 25.0f, 0.8f), "");
  EXPECT_EQ(standing(20.0f, -26.0f, 0.0f),
            "Meadows's terminal at 20, 90 leans -26 degrees, over 25");
  EXPECT_EQ(standing(20.0f, 0.0f, 0.9f),
            "Meadows's terminal at 20, 90 is 0.9 m in the ground, which isn't "
            "from 0 to 0.8");
  EXPECT_EQ(
      Refusal([](auto& world) { Meadows(world).add_terminals()->set_x(5.0f); }),
      "Meadows's terminal at 5, 0 is in the town");
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::Terminal& terminal =
                  *Meadows(world).add_terminals();
              terminal.set_x(58.0f);
              terminal.set_z(43.0f);
            }),
            "Meadows's terminal at 58, 43 is at the crossing");
}

TEST(World, StandsItsTerminalsInTheWildWithinReach) {
  const nanommo::world::World world = World();
  for (int land = 0; land < world.lands_size(); ++land) {
    const nanommo::world::Land own = nanommo::LandOf(world, land);
    SCOPED_TRACE(own.name());
    if (own.battle()) {
      EXPECT_EQ(own.terminals_size(), 0);
      continue;
    }
    EXPECT_GE(own.terminals_size(), 1);
    EXPECT_LE(own.terminals_size(), 3);
    const nanommo::Terrain terrain(1 + own.seed(),
                                   nanommo::ShapeOf(world, land));
    for (const nanommo::world::Terminal& terminal : own.terminals()) {
      SCOPED_TRACE(testing::Message() << terminal.x() << ", " << terminal.z());
      EXPECT_FALSE(terrain.Walkable(terminal.x(), terminal.z()));
      for (const nanommo::Tree& tree : terrain.trees()) {
        EXPECT_GT(std::hypot(tree.x - terminal.x(), tree.z - terminal.z()),
                  nanommo::Terrain::TrunkReach(tree) + 0.3f);
      }
      constexpr int kRound = 24;
      int open = 0;
      for (int k = 0; k < kRound; ++k) {
        const float turn = 0.2618f * static_cast<float>(k);
        open += terrain.Walkable(terminal.x() + 1.2f * std::cos(turn),
                                 terminal.z() + 1.2f * std::sin(turn));
      }
      EXPECT_GE(open, kRound / 2);
      for (const nanommo::world::Road& road : own.roads()) {
        for (const nanommo::world::Place& point : road.through()) {
          EXPECT_GT(
              std::hypot(point.x() - terminal.x(), point.z() - terminal.z()),
              8.0f);
        }
      }
    }
  }
}

TEST(World, IsInTheClientsHash) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const uint64_t hash = nanommo::ClientHash(content);
  content.world.mutable_biomes(0)->mutable_catches(0)->set_weight(1);
  content.world.mutable_biomes(0)->mutable_turf()->set_tall(0.9f);
  content.world.mutable_biomes(0)->add_plants()->set_name("clover");
  content.world.mutable_biomes(0)->mutable_floor()->set_mud(1);
  content.world.mutable_biomes(0)->add_flyers()->set_name("storks");
  content.world.mutable_lands(0)->add_pastures()->set_across(9.0f);
  content.world.mutable_lands(0)->add_roads()->set_width(9.0f);
  content.world.mutable_lands(0)->add_landmarks()->set_size(9.0f);
  content.world.mutable_biomes(0)->mutable_night()->set_stars(0.2f);
  content.world.mutable_biomes(0)->mutable_aurora()->set_strength(0.2f);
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
  EXPECT_TRUE(biomes.at("ashlands").shoals().colors().empty());
  EXPECT_TRUE(biomes.at("crypt").shoals().colors().empty());

  const nanommo::world::Biome& meadows = biomes.at("meadows");
  ASSERT_EQ(meadows.catches_size(), 3);
  for (int i = 0; i < meadows.catches_size(); ++i) {
    EXPECT_EQ(meadows.catches(i).level(), static_cast<uint32_t>(i + 1));
    EXPECT_GT(meadows.catches(i).weight(), 0u);
    EXPECT_GT(meadows.catches(i).experience(), 0u);
  }
  EXPECT_EQ(biomes.at("ashlands").catches_size(), 1);
  EXPECT_TRUE(biomes.at("crypt").catches().empty());
  EXPECT_TRUE(biomes.at("campus").catches().empty());
}

TEST(World, ShapesAWorldWithoutAFileWithTheCodesNumbers) {
  const nanommo::IslandShape plain;
  const nanommo::IslandShape shape =
      nanommo::ShapeOf(nanommo::world::World(), 0);
  EXPECT_EQ(shape.relief.hill_scale, plain.relief.hill_scale);
  EXPECT_EQ(shape.relief.peak_scale, plain.relief.peak_scale);
  EXPECT_EQ(shape.relief.sea_floor, plain.relief.sea_floor);
  EXPECT_EQ(shape.clearing_fade, plain.clearing_fade);
  EXPECT_EQ(shape.clearing_flat, plain.clearing_flat);
  EXPECT_EQ(shape.trees.lowest, plain.trees.lowest);
  EXPECT_EQ(shape.trees.highest, plain.trees.highest);
  nanommo::world::World world = World();
  world.mutable_defaults()->mutable_relief()->set_hill_scale(45.0f);
  EXPECT_EQ(nanommo::ShapeOf(world, 0).relief.hill_scale, 45.0f);
}

TEST(World, MovesAllThePlacesOfALandToItsMiddle) {
  constexpr nanommo::Place kMiddle{.x = -512.0f, .z = 512.0f};
  const nanommo::world::World world = World();
  std::map<std::string, int> moved;
  for (int land = 0; land < world.lands_size(); ++land) {
    const nanommo::world::Land own = nanommo::LandOf(world, land);
    EachPlace(
        "land", own, nanommo::LandAt(own, kMiddle),
        [&](const std::string& field, nanommo::Place from, nanommo::Place to) {
          EXPECT_FLOAT_EQ(to.x, from.x + kMiddle.x) << field;
          EXPECT_FLOAT_EQ(to.z, from.z + kMiddle.z) << field;
          ++moved[field];
        });
    EXPECT_EQ(nanommo::LandAt(own, {}).SerializeAsString(),
              own.SerializeAsString());
  }
  for (const char* field :
       {"buildings", "campfires", "castle", "courts", "crossing", "falls",
        "gates", "landmarks", "route", "signposts", "sky_islands", "squares",
        "terminals", "through", "volcano"}) {
    EXPECT_GT(moved[field], 0) << field;
  }
}

TEST(World, AMovedHouseKeepsItsDoor) {
  constexpr nanommo::Place kMiddle{.x = -512.0f, .z = 512.0f};
  const nanommo::world::World world = World();
  const nanommo::IslandShape shape = nanommo::ShapeOf(world, 0);
  const nanommo::Terrain terrain(1, shape, kMiddle);
  const nanommo::world::Land own =
      nanommo::LandAt(nanommo::LandOf(world, 0), kMiddle);
  int doors = 0;
  for (const nanommo::world::Building& building : own.town().buildings()) {
    const nanommo::world::Building filled = nanommo::Filled(building);
    if (!nanommo::RoomOf(filled)) {
      continue;
    }
    const auto room =
        std::ranges::find_if(terrain.rooms(), [&](const auto& candidate) {
          return std::hypot(candidate.x - filled.x(),
                            candidate.z - filled.z()) < 0.1f;
        });
    ASSERT_NE(room, terrain.rooms().end());
    const uint32_t quirks =
        nanommo::QuirksOf(filled, terrain.Local(filled.x(), filled.z()));
    EXPECT_EQ(room->door, nanommo::FrontOf(filled, quirks).door);
    ++doors;
  }
  EXPECT_GE(doors, 5);
}
