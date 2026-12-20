#include "common/content/buildings.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace {

nanommo::world::World World() { return *nanommo::ReadWorld(NANOMMO_CONTENT); }

// What ParseWorld says of the world file with a change made to it, or
// an empty message when it takes it.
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

// A building of the Meadows' own, in its own text, in place of the file's.
nanommo::world::Building& Only(nanommo::world::World& world,
                               const std::string& text) {
  Town(world).clear_buildings();
  nanommo::world::Building& building = *Town(world).add_buildings();
  EXPECT_TRUE(google::protobuf::TextFormat::ParseFromString(text, &building));
  return building;
}

// Adds a building, in its own text, to the Meadows' first.
void Add(nanommo::world::World& world, const std::string& text) {
  EXPECT_TRUE(google::protobuf::TextFormat::ParseFromString(
      text, Town(world).add_buildings()));
}

}  // namespace

TEST(Buildings, FillsTheDefaultsWhereABuildingIsSilent) {
  nanommo::world::Building given;
  ASSERT_TRUE(google::protobuf::TextFormat::ParseFromString(
      "x: 5 z: 5 house { width: 6 hipped: true }", &given));
  const nanommo::world::Building filled = nanommo::Filled(given);
  EXPECT_FLOAT_EQ(filled.house().width(), 6.0f);
  EXPECT_TRUE(filled.house().hipped());
  EXPECT_FLOAT_EQ(filled.house().depth(), 4.0f);
  EXPECT_FLOAT_EQ(filled.house().pitch(), 42.0f);
  EXPECT_TRUE(filled.house().timbered());
  EXPECT_EQ(filled.house().windows(), 2u);
  EXPECT_FLOAT_EQ(filled.x(), 5.0f);

  // A stall's goods of its own take the place of the first stall's.
  nanommo::world::Building stall;
  stall.mutable_stall();
  EXPECT_EQ(nanommo::Filled(stall).stall().goods_size(), 3);
  stall.mutable_stall()->add_goods(0x112233FF);
  ASSERT_EQ(nanommo::Filled(stall).stall().goods_size(), 1);
  EXPECT_EQ(nanommo::Filled(stall).stall().goods(0), 0x112233FFu);

  // A roof of 0 is the building's own, and leaves the tower open.
  nanommo::world::Building tower;
  tower.mutable_tower()->set_roof(0.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(tower).tower().roof(), 0.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(tower).tower().height(), 7.0f);

  nanommo::world::StoneWall wall;
  wall.set_height(4.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(wall).height(), 4.0f);
  EXPECT_FLOAT_EQ(nanommo::Filled(wall).merlon(), 0.6f);
}

TEST(Buildings, StandOnFootprintsThatPlayersWalkRound) {
  nanommo::world::World world = World();
  Only(world, "x: 8 z: 8 facing: 90 house { width: 6 depth: 2 }");
  Add(world, "gatehouse { way: SOUTH }");
  const nanommo::IslandShape shape = nanommo::ShapeOf(world, 0);
  // The house, the gatehouse's two towers and four pillars a gate.
  ASSERT_EQ(shape.buildings.size(),
            3u + 4u * static_cast<size_t>(world.lands(0).gates_size()));
  const nanommo::Terrain terrain(7, shape);
  // Facing east, the house is 6 m across from north to south and 2 m deep
  // from east to west.
  EXPECT_FALSE(terrain.Walkable(8.0f, 10.5f));
  EXPECT_FALSE(terrain.Walkable(8.9f, 8.0f));
  EXPECT_TRUE(terrain.Walkable(8.0f, 11.6f));
  EXPECT_TRUE(terrain.Walkable(9.5f, 8.0f));
  // The gatehouse's passage is the south way in, between its towers.
  const nanommo::Place south = terrain.WayIn(2);
  EXPECT_NEAR(south.x, 0.0f, 1e-3f);
  EXPECT_GT(south.z, 15.0f);
  EXPECT_TRUE(terrain.Walkable(0.0f, south.z));
  EXPECT_TRUE(terrain.Walkable(2.5f, south.z));
  EXPECT_FALSE(terrain.Walkable(4.0f, south.z));
  EXPECT_FALSE(terrain.Walkable(-4.0f, south.z));
  // Past the gatehouse, the palisade stands in the way.
  EXPECT_FALSE(terrain.Walkable(6.0f, south.z));
  EXPECT_TRUE(terrain.InTheWall(6.0f, south.z));
}

TEST(Buildings, PlayersWalkRoundTheWallAndTheGatesPillars) {
  const nanommo::world::World world = World();
  const nanommo::Terrain terrain(7, nanommo::ShapeOf(world, 0));
  // Through the north way in, and not through the wall beside it, though
  // just inside and outside the wall are clear.
  const nanommo::Place north = terrain.WayIn(0);
  EXPECT_TRUE(terrain.Walkable(0.0f, north.z));
  EXPECT_TRUE(terrain.InTheWall(5.0f, north.z));
  EXPECT_FALSE(terrain.InTheWall(5.0f, north.z + 1.0f));
  EXPECT_FALSE(terrain.InTheWall(5.0f, north.z - 1.2f));
  // A gate's middle is clear, and its pillars aren't.
  const nanommo::world::Gate& gate = world.lands(0).gates(0);
  EXPECT_TRUE(terrain.Walkable(gate.x(), gate.z()));
  EXPECT_FALSE(terrain.Walkable(gate.x() + nanommo::kGatePillars,
                                gate.z() - nanommo::kGatePillars));
  EXPECT_TRUE(terrain.Walkable(gate.x() + nanommo::kGatePillars, gate.z()));
}

TEST(Buildings, TheWallStopsInsideAGatehouse) {
  nanommo::world::World world = World();
  EXPECT_FLOAT_EQ(nanommo::WallStops(Town(world), 2), 3.0f);
  Add(world, "gatehouse { way: SOUTH }");
  EXPECT_FLOAT_EQ(nanommo::WallStops(Town(world), 2), 5.1f);
  EXPECT_FLOAT_EQ(nanommo::WallStops(Town(world), 0), 3.0f);
}

TEST(Buildings, TheFilesVillageStandsClearOfThePathsAndThePeople) {
  const nanommo::world::World world = World();
  EXPECT_GE(nanommo::LandOf(world, 0).town().buildings_size(), 6);
  const nanommo::Terrain terrain(0, nanommo::ShapeOf(world, 0));
  // Down the middle of each way in, out from the square.
  for (int step = 0; step <= 18; ++step) {
    const auto out = static_cast<float>(step);
    for (const auto& [x, z] : std::vector<std::array<float, 2>>{
             {out, 0.0f}, {-out, 0.0f}, {0.0f, out}, {0.0f, -out}}) {
      EXPECT_FALSE(terrain.InABuilding(x, z)) << x << ", " << z;
    }
  }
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
  // Facing is a bearing, which can be below zero, and a chimney of 0 is none.
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 facing: -45 house { chimney: 0 }");
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 house { pitch: 80 }");
            }),
            "Meadows's house at 6, 6 has a roof pitched at 80 degrees, "
            "where a roof is from 10 to 70");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 house { storeys: 4 jetty: 0 }");
            }),
            "");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 house { storeys: 5 }");
            }),
            "Meadows's house at 6, 6 has 5 storeys, where its kind has 1 to 4");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 house { storeys: 0 }");
            }),
            "Meadows's house at 6, 6 has 0 storeys, where its kind has 1 to 4");
  EXPECT_EQ(
      Refusal([](auto& world) { Only(world, "x: 6 z: 6 tower { sides: 3 }"); }),
      "Meadows's tower at 6, 6 has 3 sides, where its kind has 5 to 32");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 windmill { taper: 1 }");
            }),
            "Meadows's windmill at 6, 6 tapers to nothing, with a taper "
            "of 1, which needs to be below 1");
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "x: 6 z: 6 gatehouse { arch: 6 }");
            }),
            "Meadows's gatehouse at 6, 6 has an arch of 6 m, which needs "
            "to be lower than its towers, of 5.2 m");
}

TEST(Buildings, RefusesBuildingsInTheWayOfTheTown) {
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 19 z: 11 house {}"); }),
            "Meadows's house at 19, 11 reaches past its town's wall at its "
            "nearest, 22.96 m out");
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 1 z: 1 well {}"); }),
            "Meadows's well at 1, 1 stands over the middle, where players "
            "start");
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 3 z: -11 well {}"); }),
            "Meadows's well at 3, -11 stands on the gate at 0, -10 or where "
            "players arrive from it");
  EXPECT_EQ(Refusal([](auto& world) { Only(world, "x: 0 z: 10 flag {}"); }),
            "Meadows's flag at 0, 10 stands on the campfire at 0, 9.5");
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
            "Meadows's gatehouse at its west way in stands where another "
            "gatehouse does");
  // The gate to the Crypt is 12 m east, where the wall of a town of 17 m can
  // be as near as 13.94 m and the gatehouse 1.6 m deep.
  EXPECT_EQ(Refusal([](auto& world) {
              Town(world).set_radius(17.0f);
              Town(world).clear_campfires();
              Only(world, "gatehouse { way: EAST }");
            }),
            "Meadows's gatehouse at its east way in stands on the gate at 12, "
            "0 or where players arrive from it");
  // The town's own wall is far enough out for one.
  EXPECT_EQ(
      Refusal([](auto& world) { Only(world, "gatehouse { way: EAST }"); }), "");
  // At its way in, a gatehouse can stand anywhere the wall crosses it.
  EXPECT_EQ(Refusal([](auto& world) {
              Only(world, "gatehouse { way: WEST }");
              Add(world, "x: -22.2 z: 2 flag {}");
            }),
            "Meadows's flag at -22.2, 2 stands in the gatehouse at its west "
            "way in");
  EXPECT_EQ(
      Refusal([](auto& world) {
        world.mutable_lands(1)->mutable_town()->add_buildings()->mutable_well();
      }),
      "Ashlands's well at 0, 0 stands in a land without a town");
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
}

TEST(Buildings, RefusesAnNpcInABuilding) {
  nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  EXPECT_TRUE(nanommo::CheckContent(content).ok());
  nanommo::world::Building& well =
      *content.world.mutable_lands(0)->mutable_town()->add_buildings();
  well.set_x(3.2f);
  well.set_z(-6.6f);
  well.mutable_well();
  EXPECT_EQ(nanommo::CheckContent(content).message(),
            "an NPC of kind 5 stands in a building in Meadows, at 3.2, -5.6");
}
