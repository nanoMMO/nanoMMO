#include "common/content/buildings.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/crossing.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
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

nanommo::world::Town& Town(nanommo::world::World& world) {
  return *world.mutable_lands(0)->mutable_town();
}

nanommo::world::Building& Only(nanommo::world::World& world,
                               const std::string& text) {
  Town(world).clear_buildings();
  nanommo::world::Building& building = *Town(world).add_buildings();
  EXPECT_TRUE(google::protobuf::TextFormat::ParseFromString(text, &building));
  return building;
}

void Add(nanommo::world::World& world, const std::string& text) {
  EXPECT_TRUE(google::protobuf::TextFormat::ParseFromString(
      text, Town(world).add_buildings()));
}

void PutTheGatesInTown(nanommo::world::World& world) {
  nanommo::world::Land& meadows = *world.mutable_lands(0);
  meadows.clear_crossing();
  for (nanommo::world::Gate& gate : *meadows.mutable_gates()) {
    gate.clear_inlay();
    gate.clear_mark();
  }
  meadows.mutable_gates(0)->set_x(0.0f);
  meadows.mutable_gates(0)->set_z(-10.0f);
  meadows.mutable_gates(1)->set_x(12.0f);
  meadows.mutable_gates(1)->set_z(0.0f);
}

bool Reaches(nanommo::Paths& paths, nanommo::Place from, nanommo::Place to,
             float near) {
  constexpr int kTurns = 16;
  for (float out = 0.0f; out <= near; out += 0.25f) {
    for (int turn = 0; turn < kTurns; ++turn) {
      const float angle =
          2.0f * std::numbers::pi_v<float> * static_cast<float>(turn) / kTurns;
      const nanommo::Place beside = {to.x + out * std::cos(angle),
                                     to.z + out * std::sin(angle)};
      if (!paths.Open(beside)) {
        continue;
      }
      const std::vector<nanommo::Place> way = paths.Find(from, beside);
      return !way.empty() && way.back().x == beside.x &&
             way.back().z == beside.z;
    }
  }
  return false;
}

nanommo::HouseFront Front(const nanommo::world::Building& filled) {
  return nanommo::FrontOf(
      filled, nanommo::QuirksOf(filled, {.x = filled.x(), .z = filled.z()}));
}

}  // namespace

TEST(Buildings, FillsTheDefaultsWhereABuildingIsSilent) {
  nanommo::world::Building given;
  ASSERT_TRUE(google::protobuf::TextFormat::ParseFromString(
      "x: 5 z: 5 house { width: 6 hipped: true }", &given));
  const nanommo::world::Building filled = nanommo::Filled(given);
  EXPECT_FLOAT_EQ(filled.house().width(), 6.0f);
  EXPECT_TRUE(filled.house().hipped());
  EXPECT_FLOAT_EQ(filled.house().depth(), 4.4f);
  EXPECT_FLOAT_EQ(filled.house().pitch(), 54.0f);
  EXPECT_TRUE(filled.house().timbered());
  EXPECT_EQ(filled.house().windows(), 2u);
  EXPECT_FLOAT_EQ(filled.x(), 5.0f);

  nanommo::world::Building stall;
  stall.mutable_stall();
  EXPECT_EQ(nanommo::Filled(stall).stall().goods_size(), 3);
  stall.mutable_stall()->add_goods(0x112233FF);
  ASSERT_EQ(nanommo::Filled(stall).stall().goods_size(), 1);
  EXPECT_EQ(nanommo::Filled(stall).stall().goods(0), 0x112233FFu);

  nanommo::world::Building tower;
  tower.mutable_tower()->set_roof(0.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(tower).tower().roof(), 0.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(tower).tower().height(), 7.0f);

  nanommo::world::StoneWall wall;
  wall.set_height(4.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(wall).height(), 4.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(wall).merlon(), 0.6f);
  EXPECT_FALSE(nanommo::Filled(wall).has_creeper());
  wall.mutable_creeper()->set_height(2.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(wall).creeper().height(), 2.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(wall).creeper().share(), 0.5f);
  EXPECT_EQ(nanommo::Filled(wall).creeper().leaves_size(), 3);
  wall.mutable_creeper()->add_leaves(0x8A2B22FF);
  ASSERT_EQ(nanommo::Filled(wall).creeper().leaves_size(), 1);
  EXPECT_EQ(nanommo::Filled(wall).creeper().leaves(0), 0x8A2B22FFu);
}

TEST(Buildings, StandOnFootprintsThatPlayersWalkRound) {
  nanommo::world::World world = World();
  world.mutable_lands(0)->clear_plowed_fields();
  Only(world, "x: 8 z: 8 facing: 90 house { width: 6 depth: 2 }");
  const float door = Front(nanommo::Filled(Town(world).buildings(0))).door;
  Add(world, "gatehouse { way: SOUTH }");
  const nanommo::IslandShape shape = nanommo::ShapeOf(world, 0);
  ASSERT_EQ(shape.buildings.size(),
            4u + nanommo::FootprintsOf(world.lands(0)).size());
  const nanommo::Terrain terrain(7, shape);
  EXPECT_FALSE(terrain.Walkable(8.0f, 10.5f));
  EXPECT_FALSE(terrain.Walkable(8.9f, 8.0f));
  EXPECT_TRUE(terrain.Walkable(8.0f, 11.6f));
  EXPECT_FALSE(terrain.Walkable(9.5f, 8.0f + door)) << "over the steps";
  EXPECT_TRUE(terrain.Walkable(10.1f, 8.0f + door));
  EXPECT_TRUE(terrain.Walkable(9.5f, 8.0f + door - 1.5f));
  EXPECT_TRUE(terrain.Walkable(9.5f, 8.0f - door));
  const nanommo::Place south = terrain.WayIn(2);
  EXPECT_NEAR(south.x, 0.0f, 1e-3f);
  EXPECT_GT(south.z, 15.0f);
  EXPECT_TRUE(terrain.Walkable(0.0f, south.z));
  EXPECT_TRUE(terrain.Walkable(2.5f, south.z));
  EXPECT_FALSE(terrain.Walkable(4.0f, south.z));
  EXPECT_FALSE(terrain.Walkable(-4.0f, south.z));
  const float beside = std::sqrt(south.z * south.z - 36.0f);
  EXPECT_TRUE(terrain.InTheWall(6.0f, beside));
}

TEST(Buildings, PlayersWalkRoundTheWall) {
  const nanommo::world::World world = World();
  const nanommo::Terrain terrain(7, nanommo::ShapeOf(world, 0));
  const nanommo::Place north = terrain.WayIn(0);
  EXPECT_TRUE(terrain.Walkable(0.0f, north.z));
  EXPECT_TRUE(terrain.InTheWall(5.0f, north.z));
  EXPECT_FALSE(terrain.InTheWall(5.0f, north.z + 1.0f));
  EXPECT_FALSE(terrain.InTheWall(5.0f, north.z - 1.2f));
}

TEST(Buildings, PillarsStandRoundAGateOutsideACrossing) {
  const nanommo::world::World world = World();
  const auto walkable = [&world](int land, float across, float out) {
    const nanommo::Terrain terrain(7, nanommo::ShapeOf(world, land));
    const nanommo::world::Gate& gate = world.lands(land).gates(0);
    const nanommo::GateAxes axes =
        land == 0 ? nanommo::AxesOf(world.lands(0).crossing(), gate)
                  : nanommo::GateAxes{.x = gate.x(), .z = gate.z()};
    const nanommo::Place at = axes.At(across, out);
    return terrain.Walkable(at.x, at.z);
  };
  constexpr float kPillars = nanommo::kGatePillars;
  for (const int land : {0, 1}) {
    EXPECT_TRUE(walkable(land, 0.0f, 0.0f));
    EXPECT_EQ(walkable(land, kPillars, kPillars), land == 0);
    EXPECT_TRUE(walkable(land, kPillars, 0.0f));
  }
}

TEST(Buildings, TheWallStopsInsideAGatehouse) {
  nanommo::world::World world = World();
  EXPECT_FLOAT_EQ(nanommo::WallStops(Town(world), 2), 3.0f);
  Add(world, "gatehouse { way: SOUTH }");
  EXPECT_FLOAT_EQ(nanommo::WallStops(Town(world), 2), 5.1f);
  EXPECT_FLOAT_EQ(nanommo::WallStops(Town(world), 0), 3.0f);
}

TEST(Buildings, APassageLeavesTheWayThroughAHouseOpen) {
  nanommo::world::World world = World();
  world.mutable_lands(0)->clear_gates();
  Only(world, "x: 8 z: 0 house { width: 6 depth: 4 passage: 2.4 }");
  Add(world, "x: -8 z: 0 facing: 90 clock_tower { passage: 2.4 }");
  const nanommo::Terrain terrain(7, nanommo::ShapeOf(world, 0));
  for (float along = -4.0f; along <= 4.0f; along += 0.25f) {
    EXPECT_TRUE(terrain.Walkable(8.0f, along)) << along;
    EXPECT_TRUE(terrain.Walkable(8.8f, along)) << along;
    EXPECT_TRUE(terrain.Walkable(-8.0f + along, 0.0f)) << along;
  }
  EXPECT_FALSE(terrain.Walkable(9.5f, 0.0f));
  EXPECT_FALSE(terrain.Walkable(6.5f, 0.0f));
  EXPECT_FALSE(terrain.Walkable(-8.0f, 1.8f));
}

TEST(Buildings, AShopsWindowStandsBesideItsDoor) {
  nanommo::world::Building shop;
  for (uint32_t seed = 1; seed < 40; ++seed) {
    shop.mutable_house()->set_shopfront(true);
    shop.mutable_house()->set_width(4.2f);
    shop.mutable_house()->set_seed(seed);
    const nanommo::HouseFront front = Front(nanommo::Filled(shop));
    EXPECT_GT(front.bay_width, 1.0f);
    EXPECT_GE(std::abs(front.bay - front.door),
              (front.bay_width + nanommo::HouseFront::kDoor) / 2.0f)
        << seed;
    EXPECT_LE(std::abs(front.bay) + front.bay_width / 2.0f, 2.1f) << seed;
    EXPECT_LE(std::abs(front.door) + nanommo::HouseFront::kStoop / 2.0f, 2.1f)
        << seed;
  }
}

TEST(Buildings, TheFilesSquareAndItsWaysAreOpen) {
  const nanommo::world::World world = World();
  const nanommo::world::Land meadows = nanommo::LandOf(world, 0);
  EXPECT_GE(meadows.town().buildings_size(), 20);
  const nanommo::Terrain terrain(0, nanommo::ShapeOf(world, 0));
  const nanommo::world::Square& square = meadows.town().paving().squares(0);
  for (int step = 0; step <= 12; ++step) {
    const auto out = static_cast<float>(step);
    const float turn = out * std::numbers::pi_v<float> / 6.0f;
    constexpr float kRoundTheFountain = 4.8f;
    for (const auto& [x, z] : std::vector<std::array<float, 2>>{
             {out, 0.0f},
             {-out, -0.25f * out},
             {0.0f, out},
             {square.x() + kRoundTheFountain * std::cos(turn),
              square.z() + kRoundTheFountain * std::sin(turn)}}) {
      EXPECT_FALSE(terrain.InABuilding(x, z)) << x << ", " << z;
    }
  }
  int room = 0;
  const auto reach = static_cast<int>(square.across() / 2.0f);
  for (int i = -reach; i <= reach; ++i) {
    for (int j = -reach; j <= reach; ++j) {
      room += std::hypot(i, j) < reach &&
              terrain.Walkable(square.x() + static_cast<float>(i),
                               square.z() + static_cast<float>(j));
    }
  }
  EXPECT_GE(room, 300) << "a hundred players each need a few squares of it";
}

TEST(Buildings, PlayersWalkToEachNpcGateAndFireInTown) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::world::Land meadows = nanommo::LandOf(content.world, 0);
  for (const uint32_t seed : {1u, 2u, 7u, 90u}) {
    const nanommo::Terrain terrain(seed, nanommo::ShapeOf(content.world, 0));
    nanommo::Paths paths(terrain);
    std::vector<std::pair<std::string, nanommo::Place>> places;
    for (const nanommo::npcs::Spawn& spawn : content.npcs.spawns) {
      if (spawn.land() == meadows.name() &&
          spawn.way() == nanommo::npcs::Spawn::NONE) {
        places.push_back({"the NPC of kind " + std::to_string(spawn.kind()),
                          {spawn.x(), spawn.z()}});
      }
    }
    ASSERT_GE(places.size(), 8u);
    for (const nanommo::world::Gate& gate : meadows.gates()) {
      places.push_back({"the gate to " + gate.to(), {gate.x(), gate.z()}});
    }
    for (const nanommo::world::Place& fire : meadows.town().campfires()) {
      places.push_back({"a fire", {fire.x(), fire.z()}});
    }
    std::vector<nanommo::Place> starts = {{0.0f, 0.0f}};
    for (int way = 0; way < 4; ++way) {
      const nanommo::Place in = terrain.WayIn(way);
      starts.push_back({in.x * 1.1f, in.z * 1.1f});
    }
    for (const nanommo::Place& start : starts) {
      for (const auto& [what, place] : places) {
        EXPECT_TRUE(Reaches(paths, start, place, 2.5f))
            << what << " from " << start.x << ", " << start.z
            << " with a seed of " << seed;
      }
    }
  }
}

TEST(Buildings, PlayersWalkUpToEachDoorInTheFile) {
  const nanommo::world::World world = World();
  const nanommo::world::Land meadows = nanommo::LandOf(world, 0);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(world, 0));
  nanommo::Paths paths(terrain);
  int doors = 0;
  for (const nanommo::world::Building& given : meadows.town().buildings()) {
    const nanommo::world::Building building = nanommo::Filled(given);
    const nanommo::world::House& house = building.house();
    if (!building.has_house() || house.passage() > 0.0f) {
      continue;
    }
    const float yaw = building.facing() * std::numbers::pi_v<float> / 180.0f;
    const float ahead =
        house.depth() / 2.0f + nanommo::HouseFront::kStoopOut + 0.8f;
    const float across = Front(building).door;
    const nanommo::Place door = {
        building.x() + across * std::cos(yaw) + ahead * std::sin(yaw),
        building.z() + across * std::sin(yaw) - ahead * std::cos(yaw)};
    EXPECT_TRUE(Reaches(paths, {0.0f, 0.0f}, door, 1.0f))
        << nanommo::Described(building);
    ++doors;
  }
  EXPECT_GE(doors, 28);
}

TEST(Buildings, RefusesBuildingsThatDontFit) {
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 5 z: 5 well {}"); }), "");
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 5 z: 5"); }),
            "Meadows's building at 5, 5 is of no kind, where it needs one, "
            "such as a house, a tower or a well");
  EXPECT_EQ(
      Refusal([](auto& world) { Only(world, "x: 5 z: 5 house { width: 0 }"); }),
      "Meadows's house at 5, 5 has a width of 0, which needs to be above "
      "zero");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 5 z: 5 house { width: -2 }");
            }),
            "Meadows has a town.buildings.house.width of -2, which is below "
            "zero");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 5 z: 5 facing: -45 house { chimney: 0 }");
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 house { pitch: 80 }");
            }),
            "Meadows's house at 6, 6 has a roof pitched at 80 degrees, "
            "where a roof is from 10 to 70");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 5 z: 5 house { storeys: 4 jetty: 0 }");
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 house { storeys: 5 }");
            }),
            "Meadows's house at 6, 6 has 5 storeys, where the kind has 1 to 4");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 house { storeys: 0 }");
            }),
            "Meadows's house at 6, 6 has 0 storeys, where the kind has 1 to 4");
  EXPECT_EQ(
      Refusal([](auto& world) { Only(world, "x: 6 z: 6 tower { sides: 3 }"); }),
      "Meadows's tower at 6, 6 has 3 sides, where the kind has 5 to 32");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 windmill { taper: 1 }");
            }),
            "Meadows's windmill at 6, 6 tapers to nothing, with a taper "
            "of 1, which needs to be below 1");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 gatehouse { arch: 6 }");
            }),
            "Meadows's gatehouse at 6, 6 has an arch of 6 m, which needs "
            "to be lower than the towers, of 5.2 m");
}

TEST(Buildings, RefusesFountainsWhoseWaterMissesTheBowlBelow) {
  const auto fountain = [](const std::string& bowls) {
    return Refusal([&bowls](auto& world) {
      Only(world, "x: 6 z: 6 fountain { radius: 3 " + bowls + " }");
    });
  };
  EXPECT_EQ(fountain("bowls { radius: 1.6 height: 1.5 }"), "");
  EXPECT_NE(fountain("bowls { radius: 2.6 height: 1.5 }").find("2.6 m at 1.5"),
            std::string::npos);
  EXPECT_NE(fountain("bowls { radius: 1.6 height: 0.8 }").find("1.6 m at 0.8"),
            std::string::npos);
  EXPECT_NE(fountain("coins: 300").find("300 coins"), std::string::npos);
}

TEST(Buildings, AnAutomatonOnAWallLeavesTheGroundFree) {
  nanommo::world::World world = World();
  Only(world, "x: 8 z: 8 automaton { name: \"sweeper\" across: 2 }");
  EXPECT_TRUE(
      nanommo::Terrain(7, nanommo::ShapeOf(world, 0)).InABuilding(8.0f, 8.0f));
  Only(world, "x: 8 z: 8 automaton { name: \"sweeper\" lift: 3 }");
  EXPECT_FALSE(
      nanommo::Terrain(7, nanommo::ShapeOf(world, 0)).InABuilding(8.0f, 8.0f));
}

TEST(Buildings, RefusesBuildingsInTheWayOfTheTown) {
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 35 z: 15 house {}"); }),
            "Meadows's house at 35, 15 reaches past the town wall where it's "
            "nearest, 39.8266 m out");
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 1 z: 1 well {}"); }),
            "Meadows's well at 1, 1 stands over the middle, where players "
            "start");
  EXPECT_EQ(Refusal([](auto& world) {
              PutTheGatesInTown(world);
              Only(world, "x: 3 z: -11 well {}");
            }),
            "Meadows's well at 3, -11 stands on the gate at 0, -10 or where "
            "players arrive from it");
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 8 z: 1 flag {}"); }),
            "Meadows's flag at 8, 1 stands on the campfire at 9, 0.2");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 well {}");
              Add(world, "x: 8 z: 6 stall {}");
            }),
            "Meadows's stall at 8, 6 stands in the well at 6, 6");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 well {}");
              Add(world, "x: 9 z: 6 stall {}");
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "gatehouse { way: WEST }");
              Add(world, "gatehouse { way: WEST }");
            }),
            "Meadows's gatehouse at the west way in stands where another "
            "gatehouse does");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).set_radius(17.0f);
              Town(world).clear_corners();
              Town(world).clear_campfires();
              PutTheGatesInTown(world);
              Only(world, "gatehouse { way: EAST }");
            }),
            "Meadows's gatehouse at the east way in stands on the gate at 12, "
            "0 or where players arrive from it");
  EXPECT_EQ(
      Refusal([](auto& world) { Only(world, "gatehouse { way: EAST }"); }), "");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "gatehouse { way: WEST }");
              Add(world, "x: -35.4 z: 3.8 flag {}");
            }),
            "Meadows's flag at -35.4, 3.8 stands in the gatehouse at the west "
            "way in");
  EXPECT_EQ(
      Refusal([](auto& world) {
        world.mutable_lands(1)->mutable_town()->add_buildings()->mutable_well();
      }),
      "Ashlands's well at 0, 0 stands in a land without a town");
}

TEST(Buildings, RefusesQuirksThatCantBeBuilt) {
  const auto house = [](const std::string& quirks) {
    return Refusal([&quirks](auto& world) {
      Only(world, "x: 5 z: 5 house { " + quirks + " }");
    });
  };
  EXPECT_EQ(house("crooked: 1.5 sweep: 1 dormers: 4 chimneys: 4"), "");
  EXPECT_EQ(
      house("crooked: 1.6"),
      "Meadows's house at 5, 5 has a crooked of 1.6, where the most is 1.5");
  EXPECT_EQ(house("sweep: 1.1"),
            "Meadows's house at 5, 5 has a sweep of 1.1, where the most is 1");
  EXPECT_EQ(house("dormers: 5"),
            "Meadows's house at 5, 5 has 5 dormers, where the kind has 0 to 4");
  EXPECT_EQ(
      house("chimneys: 5"),
      "Meadows's house at 5, 5 has 5 chimneys, where the kind has 0 to 4");
  EXPECT_EQ(house("width: 5 passage: 2.4"), "");
  EXPECT_EQ(house("width: 3 passage: 2.4"),
            "Meadows's house at 5, 5 has a passage of 2.4 m in a width of 3 m, "
            "where each side needs 0.6 m");
}

TEST(Buildings, RefusesStreetsThatCantBeLaid) {
  EXPECT_EQ(Refusal([](auto& world) { Town(world).set_snow(1.0f); }), "");
  EXPECT_EQ(Refusal([](auto& world) { Town(world).set_snow(1.2f); }),
            "Meadows's town has 1.2 of snow, where a share is from 0 to 1");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_paving()->set_cobble(0.1f);
            }),
            "Meadows's town is paved with cobbles of 0.1 m, where the smallest "
            "are 0.2 m");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_paving()->add_lanes()->set_width(2.0f);
            }),
            "Meadows's town has a lane 2 m wide through 0 places, where a lane "
            "needs a width and two places");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_garlands(0)->set_height(3.0f);
            }),
            "Meadows's town has a string of lights from -2.5, 14 that hangs "
            "down to 1.9 m, where a rider needs 2.5 m");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_garlands(0)->clear_colors();
            }),
            "Meadows's town has a string of lights from -2.5, 14 with 18 bulbs "
            "in 0 colors, where it has 1 to 60 bulbs in 1 to 16 colors");
}

TEST(Buildings, RefusesAStoneWallThatCantStand) {
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_stone_wall()->set_merlon(0.0f);
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_stone_wall()->set_course(0.0f);
            }),
            "Meadows's stone wall has a course of 0, which needs to be above "
            "zero");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_stone_wall()->set_moss_share(1.5f);
            }),
            "Meadows's stone wall has a moss_share of 1.5, where a share is "
            "from 0 to 1");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_stone_wall()->set_worn(1.5f);
            }),
            "Meadows's stone wall has a worn of 1.5, where a share is from 0 "
            "to 1");
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).mutable_stone_wall()->set_batter(2.0f);
            }),
            "Meadows's stone wall has a batter of 2 m, which needs to be from "
            "0 to the thickness of 1.4 m");
  EXPECT_EQ(
      Refusal([](auto& world) {
        Town(world).mutable_stone_wall()->mutable_creeper()->set_leaf(0.0f);
      }),
      "Meadows's stone wall's creeper has a leaf of 0, which needs to "
      "be above zero");
  EXPECT_EQ(Refusal([](auto& world) {
              nanommo::world::StoneWall& wall =
                  *Town(world).mutable_stone_wall();
              for (const auto set : {&nanommo::world::StoneWall::set_uneven,
                                     &nanommo::world::StoneWall::set_worn,
                                     &nanommo::world::StoneWall::set_footing,
                                     &nanommo::world::StoneWall::set_repairs,
                                     &nanommo::world::StoneWall::set_buttresses,
                                     &nanommo::world::StoneWall::set_drains,
                                     &nanommo::world::StoneWall::set_tufts}) {
                (wall.*set)(0.0f);
              }
            }),
            "");
}

TEST(Buildings, RefusesAnNpcInABuilding) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  nanommo::world::Building& well =
      *content.world.mutable_lands(0)->mutable_town()->add_buildings();
  well.set_x(4.3f);
  well.set_z(-20.6f);
  well.mutable_well();
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "an NPC of kind 5 stands in a building in Meadows, at 5.2, -21.28");
}
