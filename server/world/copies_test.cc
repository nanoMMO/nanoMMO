#include "server/world/copies.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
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

// By their places in Lands().
constexpr int kMeadows = 0;
constexpr int kAshlands = 1;
constexpr int kCrypt = 2;
constexpr int kCampus = 3;

// The first gate that leads to the land, which for the others is the
// Meadows' one.
nanommo::Place GateTo(int land) {
  return std::ranges::find(nanommo::Gates(), land, &nanommo::Gate::to)->place;
}

// The id of the copy the player's in.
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

// A skeleton in the Crypt, away from where players come in.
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

}  // namespace

TEST(Copies, StartWithACopyOfEachOpenLand) {
  const nanommo::Copies copies(1, {});

  // The Meadows and the Ashlands, and not Campus Martius, which runs apart.
  ASSERT_EQ(copies.all().size(), 2);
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

  // Someone saved in a land it doesn't run starts in the middle of the field,
  // and someone saved in the field starts in the Meadows' middle in the world.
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

TEST(Copies, TakeAPlayerThroughTheGate) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kAshlands);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows});
  copies.Step(kTick);

  ASSERT_NE(copies.Of(7), nullptr);
  EXPECT_EQ(copies.Of(7)->land, kAshlands);
  EXPECT_EQ(copies.Of(7)->world.players().at(7).land, kAshlands);
  EXPECT_EQ(copies.players(), 1);
}

TEST(Copies, GiveEachPlayerADungeonOfTheirOwn) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kCrypt);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows});
  copies.Join(8, {.name = "bob", .x = gate.x, .z = gate.z, .land = kMeadows});
  copies.Step(kTick);

  ASSERT_NE(copies.Of(7), nullptr);
  ASSERT_NE(copies.Of(8), nullptr);
  EXPECT_EQ(copies.Of(7)->land, kCrypt);
  EXPECT_EQ(copies.Of(7)->owner, 7);
  EXPECT_EQ(copies.Of(8)->owner, 8);
  EXPECT_NE(CopyOf(copies, 7), CopyOf(copies, 8));
  EXPECT_EQ(copies.all().size(), 4);
  EXPECT_EQ(copies.players(), 2);
}

TEST(Copies, KeepAnEmptyDungeonForItsPlayerForAWhile) {
  nanommo::Copies copies(1, {});
  const nanommo::Place gate = GateTo(kCrypt);
  const nanommo::Player alice{
      .name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows};
  copies.Join(7, alice);
  copies.Step(kTick);
  const uint32_t crypt = CopyOf(copies, 7);
  copies.Leave(7);

  // Back in before it goes, she finds the copy she left.
  copies.Step(nanommo::Copies::kEmptyLife - std::chrono::seconds(1));
  copies.Join(7, alice);
  copies.Step(kTick);
  EXPECT_EQ(CopyOf(copies, 7), crypt);

  copies.Leave(7);
  copies.Step(nanommo::Copies::kEmptyLife);
  EXPECT_FALSE(copies.all().contains(crypt));
  EXPECT_EQ(copies.all().size(), 2);
}

TEST(Copies, StopADungeonWithNobodyInIt) {
  nanommo::Copies copies(1, CryptWithASkeleton());
  const nanommo::Place gate = GateTo(kCrypt);
  copies.Join(7, {.name = "alice", .x = gate.x, .z = gate.z, .land = kMeadows});
  copies.Step(kTick);
  const nanommo::Copy& crypt = *copies.Of(7);
  ASSERT_EQ(crypt.world.monsters().size(), 1);
  const nanommo::Monster& skeleton = crypt.world.monsters().begin()->second;

  // With alice in it, the skeleton wanders off.
  const nanommo::Coordinate start_x = skeleton.x;
  const nanommo::Coordinate start_z = skeleton.z;
  RunFor(copies, std::chrono::seconds(10));
  EXPECT_TRUE(skeleton.x != start_x || skeleton.z != start_z);

  // With nobody in it, it stands where it is.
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
  copies.Step(kTick);

  // In her copy of the Crypt, the skeleton thinks, and the time is all the
  // copies' time.
  copies.Step(kTick);
  EXPECT_EQ(copies.thinking().monsters, 1);
  std::chrono::nanoseconds took{0};
  for (const auto& [id, copy] : copies.all()) {
    took += copy.world.thinking().took;
  }
  EXPECT_EQ(copies.thinking().took, took);

  // With nobody in it, the copy stops, and so does its skeleton.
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

  // While the lobbies last, each faction waits in a copy of its own, in the
  // middle of its room.
  campus.Join(7, {.name = "alice", .faction = 1, .land = kCampus});
  campus.Join(8, {.name = "bob", .faction = 2, .land = kCampus});
  campus.Join(9, {.name = "carol", .faction = 1, .land = kCampus});
  EXPECT_EQ(CopyOf(campus, 7), CopyOf(campus, 9));
  EXPECT_NE(CopyOf(campus, 7), CopyOf(campus, 8));
  EXPECT_EQ(campus.Of(7)->lobby, 1u);
  EXPECT_EQ(campus.Of(8)->lobby, 2u);
  EXPECT_EQ(campus.Of(8)->world.players().at(8).x, 0.0f);
  EXPECT_EQ(campus.Waiting(), (std::map<uint32_t, uint32_t>{{1, 2}, {2, 1}}));

  // The fight takes them all to the field, each at their faction's base.
  const std::vector<uint32_t> mustered = campus.Muster();
  EXPECT_EQ(mustered.size(), 3u);
  EXPECT_EQ(campus.field()->phase(), nanommo::Phase::kFight);
  for (const uint32_t id : {7u, 8u, 9u}) {
    EXPECT_EQ(campus.Of(id)->lobby, 0u);
    EXPECT_NE(campus.Of(id)->world.field(), nullptr);
  }
  EXPECT_EQ(campus.Of(7)->world.players().at(7).z, -40.0f);
  EXPECT_EQ(campus.Of(8)->world.players().at(8).x, 34.6f);

  // Once it's fighting, a newcomer goes straight to the field.
  campus.Join(10, {.name = "dave", .faction = 2, .land = kCampus});
  EXPECT_EQ(CopyOf(campus, 10), CopyOf(campus, 7));
}
