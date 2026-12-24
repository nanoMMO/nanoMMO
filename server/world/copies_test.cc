#include "server/world/copies.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/campus.h"
#include "common/content/content.h"
#include "common/content/monsters.h"
#include "common/terrain/lands.h"
#include "server/world/field.h"
#include "server/world/world.h"

namespace {
constexpr std::chrono::milliseconds kTick(50);

constexpr int kMeadows = 0;
constexpr int kAshlands = 1;
constexpr int kCrypt = 2;
constexpr int kCampus = 3;

nanommo::Place GateTo(int land) {
  return std::ranges::find(nanommo::Gates(), land, &nanommo::Gate::to)->place;
}

uint32_t CopyOf(const nanommo::Copies& copies, uint32_t id) {
  for (const auto& [copy_id, copy] : copies.all()) {
    if (copy.world.players().contains(id)) {
      return copy_id;
    }
  }
  return 0;
}

void RunFor(nanommo::Copies& copies, std::chrono::seconds time) {
  for (std::chrono::nanoseconds run{0}; run < time; run += kTick) {
    copies.Step(kTick);
  }
}

nanommo::Content CryptWithASkeleton() {
  nanommo::Content content;
  content.monsters = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Skeleton"
      level: 1
      max_health: 50
      experience: 50
      fight {
        damage: 5
        swing_ms: 900
        hit_ms: 650
        reach: 1.2
        sight: 3
        leash: 4
        wander: 3
      }
    }
    spawns { kind: 1 land: "Crypt" x: 6 z: 0 }
  )pb");
  return content;
}

std::size_t OpenLands() {
  return static_cast<std::size_t>(std::ranges::count_if(
      nanommo::Lands(),
      [](const nanommo::Land& land) { return !land.dungeon && !land.battle; }));
}

}  // namespace

TEST(Copies, StartWithACopyOfEachOpenLand) {
  const nanommo::Copies copies(1, {});

  ASSERT_EQ(copies.all().size(), OpenLands());
  for (const auto& [id, copy] : copies.all()) {
    EXPECT_FALSE(nanommo::Lands()[copy.land].dungeon);
    EXPECT_FALSE(nanommo::Lands()[copy.land].battle);
    EXPECT_EQ(copy.owner, 0);
  }
}

TEST(Copies, CampusMartiusRunsItsFieldAlone) {
  nanommo::Copies campus(1, {}, true);
  ASSERT_EQ(campus.all().size(), 1);
  EXPECT_EQ(campus.all().begin()->second.land, kCampus);

  campus.Join(7, {.name = "alice", .x = 3.0f, .z = 4.0f, .land = kMeadows});
  EXPECT_EQ(campus.Of(7)->land, kCampus);
  EXPECT_EQ(campus.Of(7)->world.players().at(7).land, kCampus);
  EXPECT_EQ(campus.Of(7)->world.players().at(7).x, 0.0f);
  nanommo::Copies world(1, {});
  world.Join(7, {.name = "alice", .x = 3.0f, .z = 4.0f, .land = kCampus});
  EXPECT_EQ(world.Of(7)->land, kMeadows);
  EXPECT_EQ(world.Of(7)->world.players().at(7).z, 0.0f);
}

TEST(Copies, ShareAnOpenLand) {
  nanommo::Copies copies(1, {});
  copies.Join(7, {.name = "alice", .land = kMeadows});
  copies.Join(8, {.name = "bob", .land = kMeadows});

  EXPECT_EQ(CopyOf(copies, 7), CopyOf(copies, 8));
  EXPECT_EQ(copies.Of(7)->land, kMeadows);
}

TEST(Copies, TakeAPlayerThroughTheGateOnRequest) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kAshlands);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows});
  RunFor(copies, std::chrono::seconds(1));
  EXPECT_EQ(copies.Of(7)->land, kMeadows);

  ASSERT_TRUE(copies.GoThrough(7, kAshlands).ok());
  ASSERT_NE(copies.Of(7), nullptr);
  EXPECT_EQ(copies.Of(7)->land, kAshlands);
  EXPECT_EQ(copies.Of(7)->world.players().at(7).land, kAshlands);
  EXPECT_EQ(copies.players(), 1);
  RunFor(copies, std::chrono::seconds(1));
  EXPECT_EQ(copies.Of(7)->land, kAshlands);
}

TEST(Copies, TakeAPlayerFromTheReachOfTheGateAlone) {
  constexpr float kReach = nanommo::kPassageReach + nanommo::kPassageLead;
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kAshlands);
  copies.Join(7, {.name = "alice",
                  .x = gate.x,
                  .z = gate.z - kReach - 0.1f,
                  .land = kMeadows});
  copies.Join(8, {.name = "bob",
                  .x = gate.x,
                  .z = gate.z - kReach + 0.1f,
                  .land = kMeadows});

  EXPECT_EQ(copies.GoThrough(7, kAshlands).message(),
            "You're too far away from the gate.");
  EXPECT_EQ(copies.Of(7)->land, kMeadows);
  EXPECT_TRUE(copies.GoThrough(8, kAshlands).ok());
  EXPECT_EQ(copies.Of(8)->land, kAshlands);
}

TEST(Copies, RefuseALandThatNoGateLeadsTo) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kAshlands);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows});

  for (const uint32_t to : {uint32_t{kMeadows}, uint32_t{kCampus}, 99u,
                            std::numeric_limits<uint32_t>::max()}) {
    EXPECT_EQ(copies.GoThrough(7, to).message(), "No gate here leads there.");
  }
  EXPECT_EQ(copies.GoThrough(7, kCrypt).message(),
            "You're too far away from the gate.");
  EXPECT_EQ(copies.Of(7)->land, kMeadows);
}

TEST(Copies, KeepTheDeadOutOfAGate) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kAshlands);
  copies.Join(7, {.name = "alice",
                  .x = gate.x,
                  .z = gate.z,
                  .motion = nanommo::Motion::kDead,
                  .land = kMeadows});

  EXPECT_EQ(copies.GoThrough(7, kAshlands).message(),
            "You can't, while you're dead.");
  EXPECT_EQ(copies.Of(7)->land, kMeadows);
}

TEST(Copies, TurnAPlayerToTheCenterOfTheCrossing) {
  nanommo::Copies copies(1, {});
  const nanommo::Gate& gate =
      *std::ranges::find(nanommo::Gates(), kAshlands, &nanommo::Gate::to);
  const nanommo::Gate& back = nanommo::Twin(gate);
  copies.Join(7, {.name = "alice",
                  .x = back.place.x,
                  .z = back.place.z,
                  .yaw = 1.0f,
                  .land = kAshlands});

  ASSERT_TRUE(copies.GoThrough(7, kMeadows).ok());
  ASSERT_EQ(copies.Of(7)->land, kMeadows);
  const nanommo::Player& alice = copies.Of(7)->world.players().at(7);
  ASSERT_TRUE(gate.facing.has_value());
  EXPECT_FLOAT_EQ(alice.yaw, *gate.facing);
}

TEST(Copies, GiveEachPlayerADungeonOfTheirOwn) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kCrypt);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows});
  copies.Join(8, {.name = "bob", .x = gate.x, .z = gate.z, .land = kMeadows});
  ASSERT_TRUE(copies.GoThrough(7, kCrypt).ok());
  ASSERT_TRUE(copies.GoThrough(8, kCrypt).ok());

  ASSERT_NE(copies.Of(7), nullptr);
  ASSERT_NE(copies.Of(8), nullptr);
  EXPECT_EQ(copies.Of(7)->land, kCrypt);
  EXPECT_EQ(copies.Of(7)->owner, 7);
  EXPECT_EQ(copies.Of(8)->owner, 8);
  EXPECT_NE(CopyOf(copies, 7), CopyOf(copies, 8));
  EXPECT_EQ(copies.all().size(), OpenLands() + 2);
  EXPECT_EQ(copies.players(), 2);
}

TEST(Copies, ShareADungeonWithinAParty) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kCrypt);
  for (const uint32_t id : {7, 8, 9}) {
    copies.Join(id, {.name = "alice", .x = gate.x, .z = gate.z});
  }
  const std::vector<uint32_t> party{7, 8};
  ASSERT_TRUE(copies.GoThrough(7, kCrypt, party).ok());
  ASSERT_TRUE(copies.GoThrough(8, kCrypt, party).ok());
  ASSERT_TRUE(copies.GoThrough(9, kCrypt).ok());
  EXPECT_EQ(CopyOf(copies, 7), CopyOf(copies, 8));
  EXPECT_NE(CopyOf(copies, 7), CopyOf(copies, 9));

  const uint32_t shared = CopyOf(copies, 7);
  copies.Leave(7);
  copies.Leave(8);
  copies.Join(8, {.name = "bob", .x = gate.x, .z = gate.z});
  ASSERT_TRUE(copies.GoThrough(8, kCrypt, party).ok());
  EXPECT_EQ(CopyOf(copies, 8), shared);
}

TEST(Copies, JoinAPartyWhereItIsOverACopyMadeBefore) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kCrypt);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z});
  copies.Join(8, {.name = "bob", .x = gate.x, .z = gate.z});
  ASSERT_TRUE(copies.GoThrough(8, kCrypt).ok());
  const uint32_t before = CopyOf(copies, 8);
  copies.Leave(8);
  copies.Join(8, {.name = "bob", .x = gate.x, .z = gate.z});
  const std::vector<uint32_t> party{7, 8};
  ASSERT_TRUE(copies.GoThrough(7, kCrypt).ok());
  ASSERT_TRUE(copies.GoThrough(8, kCrypt, party).ok());
  EXPECT_NE(CopyOf(copies, 8), before);
  EXPECT_EQ(CopyOf(copies, 7), CopyOf(copies, 8));
}

TEST(Copies, KeepAnEmptyDungeonForItsPlayerForAWhile) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kCrypt);
  const nanommo::Player alice{
      .name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows};
  copies.Join(7, alice);
  ASSERT_TRUE(copies.GoThrough(7, kCrypt).ok());
  const uint32_t crypt = CopyOf(copies, 7);
  copies.Leave(7);

  copies.Step(nanommo::Copies::kEmptyLife - std::chrono::seconds(1));
  copies.Join(7, alice);
  ASSERT_TRUE(copies.GoThrough(7, kCrypt).ok());
  EXPECT_EQ(CopyOf(copies, 7), crypt);

  copies.Leave(7);
  copies.Step(nanommo::Copies::kEmptyLife);
  EXPECT_FALSE(copies.all().contains(crypt));
  EXPECT_EQ(copies.all().size(), OpenLands());
}

TEST(Copies, StopADungeonWithNobodyInIt) {
  nanommo::Copies copies(1, CryptWithASkeleton());
  const nanommo::Place gate = GateTo(kCrypt);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows});
  ASSERT_TRUE(copies.GoThrough(7, kCrypt).ok());
  const nanommo::Copy& crypt = *copies.Of(7);
  ASSERT_EQ(crypt.world.monsters().size(), 1);
  const nanommo::Monster& skeleton = crypt.world.monsters().begin()->second;

  const nanommo::Coordinate start_x = skeleton.x;
  const nanommo::Coordinate start_z = skeleton.z;
  RunFor(copies, std::chrono::seconds(10));
  EXPECT_TRUE(skeleton.x != start_x || skeleton.z != start_z);

  copies.Leave(7);
  const nanommo::Coordinate left_x = skeleton.x;
  const nanommo::Coordinate left_z = skeleton.z;
  RunFor(copies, std::chrono::seconds(10));
  EXPECT_EQ(skeleton.x, left_x);
  EXPECT_EQ(skeleton.z, left_z);
}

TEST(Copies, AddUpTheMonstersInTheCopiesTheyStep) {
  nanommo::Copies copies(1, CryptWithASkeleton());
  const nanommo::Place gate = GateTo(kCrypt);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows});
  ASSERT_TRUE(copies.GoThrough(7, kCrypt).ok());

  copies.Step(kTick);
  EXPECT_EQ(copies.thinking().monsters, 1);
  std::chrono::nanoseconds took{0};
  for (const auto& [id, copy] : copies.all()) {
    took += copy.world.thinking().took;
  }
  EXPECT_EQ(copies.thinking().took, took);

  copies.Leave(7);
  copies.Step(kTick);
  EXPECT_EQ(copies.thinking().monsters, 0);
}

TEST(Copies, CampusMartiusHoldsEachFactionInALobbyUntilTheFight) {
  nanommo::Content content;
  content.campus = *nanommo::ParseCampus(R"pb(
    openings { hour: 19 }
    minutes: 30
    lobby_minutes: 30
    bases { faction: 1 x: 0 z: -40 }
    bases { faction: 2 x: 34.6 z: 20 }
    lobby {
      sides: 6
      size: 30
      wall_thickness: 1.2
      columns: 6
      ring: 11
      column_thickness: 2.2
    }
  )pb");
  nanommo::Copies campus(1, std::move(content), true);
  campus.ResetField(true);
  ASSERT_NE(campus.field(), nullptr);
  EXPECT_EQ(campus.field()->phase(), nanommo::Phase::kLobby);

  campus.Join(7, {.name = "alice", .faction = 1, .land = kCampus});
  campus.Join(8, {.name = "bob", .faction = 2, .land = kCampus});
  campus.Join(9, {.name = "carol", .faction = 1, .land = kCampus});
  EXPECT_EQ(CopyOf(campus, 7), CopyOf(campus, 9));
  EXPECT_NE(CopyOf(campus, 7), CopyOf(campus, 8));
  EXPECT_EQ(campus.Of(7)->lobby, 1u);
  EXPECT_EQ(campus.Of(8)->lobby, 2u);
  EXPECT_EQ(campus.Of(8)->world.players().at(8).x, 0.0f);
  EXPECT_EQ(campus.Waiting(), (std::map<uint32_t, uint32_t>{{1, 2}, {2, 1}}));

  const std::vector<uint32_t> mustered = campus.Muster();
  EXPECT_EQ(mustered.size(), 3u);
  EXPECT_EQ(campus.field()->phase(), nanommo::Phase::kFight);
  for (const uint32_t id : {7u, 8u, 9u}) {
    EXPECT_EQ(campus.Of(id)->lobby, 0u);
    EXPECT_NE(campus.Of(id)->world.battlefield().field(), nullptr);
  }
  EXPECT_EQ(campus.Of(7)->world.players().at(7).z, -40.0f);
  EXPECT_EQ(campus.Of(8)->world.players().at(8).x, 34.6f);

  campus.Join(10, {.name = "dave", .faction = 2, .land = kCampus});
  EXPECT_EQ(CopyOf(campus, 10), CopyOf(campus, 7));
}
