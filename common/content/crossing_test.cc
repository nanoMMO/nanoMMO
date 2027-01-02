#include "common/content/crossing.h"

#include <cmath>
#include <cstdint>
#include <functional>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include "google/protobuf/text_format.h"
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/paths.h"
#include "common/terrain/terrain.h"

namespace {
nanommo::world::World World() { return *nanommo::ReadWorld(NANOMMO_CONTENT); }

std::string Refusal(const std::function<void(nanommo::world::Land&)>& change) {
  nanommo::world::World world = World();
  change(*world.mutable_lands(0));
  std::string text;
  EXPECT_TRUE(google::protobuf::TextFormat::PrintToString(world, &text));
  return std::string(nanommo::ParseWorld(text).status().message());
}

std::vector<nanommo::Gate> GatesOfTheMeadows() {
  std::vector<nanommo::Gate> gates;
  for (const nanommo::Gate& gate : nanommo::Gates()) {
    if (gate.land == 0) {
      gates.push_back(gate);
    }
  }
  return gates;
}

}  // namespace

TEST(Crossing, HoldsTheGatesOfTheMeadows) {
  const nanommo::world::Land meadows = nanommo::LandOf(World(), 0);
  ASSERT_EQ(meadows.gates_size(), 3);
  for (const nanommo::world::Gate& gate : meadows.gates()) {
    EXPECT_TRUE(nanommo::AtCrossing(meadows.crossing(), gate)) << gate.to();
    EXPECT_NE(gate.mark_case(), nanommo::world::Gate::MARK_NOT_SET);
  }
}

TEST(Crossing, PlayersWalkToEachGateFromTheTown) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  for (const uint32_t seed : {1u, 2u, 7u, 90u}) {
    const nanommo::Terrain terrain(seed, nanommo::ShapeOf(content.world, 0));
    nanommo::Paths paths(terrain);
    for (const nanommo::Gate& gate : GatesOfTheMeadows()) {
      for (const nanommo::Place& start :
           {nanommo::Place{0.0f, 0.0f}, terrain.WayIn(1)}) {
        const std::vector<nanommo::Place> way = paths.Find(start, gate.place);
        ASSERT_FALSE(way.empty());
        EXPECT_NEAR(way.back().x, gate.place.x, 0.5f);
        EXPECT_NEAR(way.back().z, gate.place.z, 0.5f);
      }
    }
  }
}

TEST(Crossing, PlayersArriveFacingItsCenterOutsideTheGates) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(content.world, 0));
  const nanommo::world::Crossing crossing =
      nanommo::LandOf(content.world, 0).crossing();
  for (const nanommo::Gate& gate : GatesOfTheMeadows()) {
    const nanommo::Gate& there = nanommo::Twin(gate);
    for (const float yaw : {0.0f, 2.0f, 4.0f}) {
      const nanommo::Place arrival = nanommo::Arrival(there, yaw);
      EXPECT_TRUE(terrain.Walkable(arrival.x, arrival.z));
      EXPECT_TRUE(terrain.AtCrossing(arrival.x, arrival.z));
      const float before =
          std::hypot(gate.place.x - crossing.x(), gate.place.z - crossing.z());
      EXPECT_NEAR(
          std::hypot(arrival.x - crossing.x(), arrival.z - crossing.z()),
          before - nanommo::kArrival, 1e-3f);
      const float turn =
          nanommo::ArrivalYaw(there, yaw) -
          std::atan2(crossing.x() - arrival.x, crossing.z() - arrival.z);
      EXPECT_NEAR(std::remainder(turn, 2.0f * std::numbers::pi_v<float>), 0.0f,
                  1e-3f);
      EXPECT_EQ(nanommo::GateInReach(0, arrival.x, arrival.z), nullptr);
    }
  }
  EXPECT_FALSE(nanommo::Twin(GatesOfTheMeadows().front()).facing.has_value());
}

TEST(Crossing, PillarsStandAtTheGatesElsewhere) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  int without = 0;
  for (const nanommo::Gate& gate : nanommo::Gates()) {
    const nanommo::Land& land = nanommo::Lands()[gate.land];
    EXPECT_EQ(gate.pillars, gate.land != 0 && !land.dungeon) << land.name;
    if (gate.pillars) {
      continue;
    }
    ++without;
    const nanommo::Terrain terrain(land.seed,
                                   nanommo::ShapeOf(content.world, gate.land));
    const nanommo::Place corner{gate.place.x + nanommo::kGatePillars,
                                gate.place.z - nanommo::kGatePillars};
    EXPECT_TRUE(!land.dungeon || terrain.Walkable(corner.x, corner.z));
  }
  EXPECT_GE(without, 4);
}

TEST(Crossing, PlayersArriveInCandlemereFacingTheCastle) {
  const nanommo::Content content = *nanommo::ReadContent(NANOMMO_CONTENT);
  const int candlemere = nanommo::LandNamed("Candlemere");
  const nanommo::Terrain terrain(nanommo::Lands()[candlemere].seed,
                                 nanommo::ShapeOf(content.world, candlemere));
  const nanommo::Gate& gate = *nanommo::GateBetween(0, candlemere);
  const nanommo::Place at = nanommo::Arrival(gate, 0.0f);
  const float yaw = nanommo::ArrivalYaw(gate, 0.0f);
  EXPECT_TRUE(terrain.Walkable(at.x, at.z));
  const nanommo::castle::Castle castle =
      nanommo::LandOf(content.world, candlemere).castle();
  const nanommo::Place to{castle.x() - at.x, castle.z() - at.z};
  EXPECT_GT(
      (to.x * std::sin(yaw) + to.z * std::cos(yaw)) / std::hypot(to.x, to.z),
      std::cos(0.4f));
}

TEST(Crossing, TapersLeaveTheGatesAndTheWayInOpen) {
  const nanommo::world::Land meadows = nanommo::LandOf(World(), 0);
  const nanommo::world::Crossing& crossing = meadows.crossing();
  const std::vector<nanommo::Taper> tapers = nanommo::TapersOf(meadows);
  ASSERT_EQ(tapers.size(), crossing.tapers().count());
  const nanommo::Terrain terrain(1, nanommo::ShapeOf(World(), 0));
  for (const nanommo::Taper& taper : tapers) {
    EXPECT_LT(std::hypot(taper.x - crossing.x(), taper.z - crossing.z()),
              crossing.across() / 2.0f);
    EXPECT_GE(taper.height, crossing.tapers().height().smallest());
    EXPECT_FALSE(terrain.Walkable(taper.x, taper.z));
    for (const nanommo::world::Gate& gate : meadows.gates()) {
      EXPECT_GT(std::hypot(taper.x - gate.x(), taper.z - gate.z()),
                nanommo::kGateYard);
    }
    EXPECT_GT(std::hypot(taper.x - crossing.x(),
                         taper.z - crossing.z() + crossing.across() / 2.0f),
              2.0f);
  }
}

TEST(Crossing, IsFlatAndGuarded) {
  const nanommo::world::Crossing crossing =
      nanommo::LandOf(World(), 0).crossing();
  for (const uint32_t seed : {1u, 2u, 7u, 90u}) {
    const nanommo::Terrain terrain(seed, nanommo::ShapeOf(World(), 0));
    for (float out = 0.0f; out < crossing.across() / 2.0f; out += 2.0f) {
      for (float yaw = 0.0f; yaw < 6.0f; yaw += 0.5f) {
        const float x = crossing.x() + out * std::sin(yaw);
        const float z = crossing.z() + out * std::cos(yaw);
        EXPECT_NEAR(terrain.Height(x, z), crossing.height(), 0.05f);
        EXPECT_TRUE(terrain.Guarded(x, z));
      }
    }
    EXPECT_FALSE(terrain.Guarded(crossing.x(), crossing.z() - 25.0f));
    EXPECT_FALSE(terrain.InTown(crossing.x(), crossing.z()));
    EXPECT_TRUE(terrain.Guarded(0.0f, 0.0f));
  }
}

TEST(Crossing, RefusesCrossingsThatDontAddUp) {
  EXPECT_EQ(Refusal([](auto&) {}), "");
  EXPECT_EQ(Refusal([](auto& land) { land.mutable_crossing()->clear_name(); }),
            "Meadows's crossing has no name");
  EXPECT_EQ(Refusal([](auto& land) { land.mutable_crossing()->set_slope(0); }),
            "Meadows's crossing needs an across, a height and a slope above 0");
  EXPECT_EQ(Refusal([](auto& land) {
              land.mutable_crossing()->mutable_tapers()->clear_height();
            }),
            "Meadows's crossing has tapers without a height");
  EXPECT_EQ(Refusal([](auto& land) {
              land.mutable_crossing()->mutable_tapers()->clear_height();
              land.mutable_crossing()->mutable_tapers()->set_count(0);
            }),
            "");
  EXPECT_EQ(Refusal([](auto& land) {
              land.mutable_crossing()->set_x(30.0f);
              land.mutable_crossing()->set_z(30.0f);
            }).substr(0, 25),
            "Meadows's crossing comes ");
  EXPECT_EQ(Refusal([](auto& land) { land.clear_crossing(); }),
            "Meadows's gate at 58, 52.6 has a mark or an inlay, which are for "
            "the gates of a crossing");
}

TEST(Crossing, RefusesGatesThatDontFitIt) {
  const auto ashlands_at = [](float x, float z) {
    return Refusal([x, z](auto& land) {
      land.mutable_gates(0)->set_x(x);
      land.mutable_gates(0)->set_z(z);
    });
  };
  EXPECT_EQ(ashlands_at(58.0f, 52.6f), "");
  EXPECT_EQ(ashlands_at(88.0f, 52.6f),
            "Meadows's gate at 88, 52.6 has a mark or an inlay, and is off the "
            "crossing");
  EXPECT_EQ(ashlands_at(58.0f, 46.0f),
            "Meadows's gate at 58, 46 is 3 m from the center of the crossing, "
            "which needs from 7.4 to 10");
  EXPECT_EQ(ashlands_at(53.0f, 49.0f),
            "Meadows's gate at 48.4, 43 is too close to the one at 53, 49");
  EXPECT_EQ(ashlands_at(58.0f, 33.4f),
            "Meadows's gate at 58, 33.4 stands in the way in to the crossing");
}
