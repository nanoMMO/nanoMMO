#include "client/render/picking.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

#include "common/content/continent.h"
#include "common/content/npcs.h"
#include "common/content/world.h"
#include "common/terrain/ground.h"
#include "common/terrain/place.h"
#include "common/terrain/terrain.h"

namespace {
nanommo::Figure Npc(uint32_t id, float z, bool talks) {
  nanommo::Figure npc;
  npc.id = id;
  npc.npc = true;
  npc.talks = talks;
  npc.position = {0.0f, 0.0f, z};
  return npc;
}

constexpr Vector3 kHere{0.0f, 0.0f, -6.0f};
constexpr float kReach = nanommo::kTalkReach;

}  // namespace

TEST(Picking, PicksTheNearestNpcThatTalksOrTeaches) {
  std::vector<nanommo::Figure> figures = {
      Npc(1, -10.0f, true), Npc(2, -5.0f, false), Npc(3, -7.0f, true)};
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};
  const Ray beside{.position = {2.0f, 0.5f, 0.0f},
                   .direction = {0.0f, 0.0f, -1.0f}};

  ASSERT_NE(nanommo::PickNpc(figures, ahead, kHere, kReach), nullptr);
  EXPECT_EQ(nanommo::PickNpc(figures, ahead, kHere, kReach)->id, 3u);
  EXPECT_EQ(nanommo::PickNpc(figures, beside, kHere, kReach), nullptr);

  figures.push_back(Npc(4, -6.0f, false));
  figures.back().teaches = {2};
  EXPECT_EQ(nanommo::PickNpc(figures, ahead, kHere, kReach)->id, 4u);
  figures.push_back(Npc(5, -5.5f, false));
  figures.back().quests = {1};
  EXPECT_EQ(nanommo::PickNpc(figures, ahead, kHere, kReach)->id, 5u);
  figures.push_back(Npc(6, -5.0f, false));
  figures.back().faction = 1;
  EXPECT_EQ(nanommo::PickNpc(figures, ahead, kHere, kReach)->id, 6u);
  figures.push_back(Npc(7, -4.5f, false));
  figures.back().sells.emplace_back().set_item(31);
  EXPECT_EQ(nanommo::PickNpc(figures, ahead, kHere, kReach)->id, 7u);
  figures.push_back(Npc(8, -4.0f, false));
  figures.back().meets = {4};
  EXPECT_EQ(nanommo::PickNpc(figures, ahead, kHere, kReach)->id, 8u);
  figures.push_back(Npc(9, -3.5f, false));
  figures.back().animal = true;
  EXPECT_EQ(nanommo::PickNpc(figures, ahead, kHere, kReach)->id, 9u);
}

TEST(Picking, FindsTheNearestNpcOnYourStorey) {
  nanommo::Figure you;
  you.position = kHere;
  std::vector<nanommo::Figure> figures = {Npc(1, -9.0f, true),
                                          Npc(2, -6.5f, false)};
  EXPECT_EQ(nanommo::NearestNpc(figures, you, 2.0f), nullptr);
  ASSERT_NE(nanommo::NearestNpc(figures, you, 3.0f), nullptr);
  EXPECT_EQ(nanommo::NearestNpc(figures, you, 3.0f)->id, 1u);

  figures.push_back(Npc(3, -4.5f, true));
  EXPECT_EQ(nanommo::NearestNpc(figures, you, 3.0f)->id, 3u);
  figures.back().storey = 1;
  EXPECT_EQ(nanommo::NearestNpc(figures, you, 3.0f)->id, 1u);
}

TEST(Picking, PicksTheNearestLivingMonster) {
  std::vector<nanommo::Figure> figures(3);
  for (std::size_t i = 0; i < figures.size(); ++i) {
    figures[i].id = static_cast<uint32_t>(i + 1);
    figures[i].monster = true;
    figures[i].position = {0.0f, 0.0f, -4.0f - 2.0f * static_cast<float>(i)};
  }
  figures[0].to = nanommo::protocol::MOTION_DEAD;
  figures.push_back(Npc(9, -2.0f, true));
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};

  ASSERT_NE(nanommo::PickMonster(figures, ahead, kHere), nullptr);
  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere)->id, 2u);
}

TEST(Picking, PicksATallMonsterAnywhereOnIt) {
  std::vector<nanommo::Figure> figures(1);
  figures[0].id = 1;
  figures[0].monster = true;
  figures[0].height = 1.6f;
  figures[0].position = {0.0f, 0.0f, -4.0f};
  const Ray chest{.position = {0.0f, 3.0f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};
  const Ray beside{.position = {0.8f, 0.5f, 0.0f},
                   .direction = {0.0f, 0.0f, -1.0f}};
  EXPECT_EQ(nanommo::PickMonster(figures, chest, kHere), nullptr);
  EXPECT_EQ(nanommo::PickMonster(figures, beside, kHere), nullptr);

  figures[0].height = 4.5f;
  EXPECT_EQ(nanommo::PickMonster(figures, chest, kHere), &figures[0]);
  EXPECT_EQ(nanommo::PickMonster(figures, beside, kHere), &figures[0]);
}

TEST(Picking, LeavesMonstersOutOfSight) {
  std::vector<nanommo::Figure> figures(1);
  figures[0].id = 1;
  figures[0].monster = true;
  figures[0].position = {0.0f, 0.0f, -49.0f};
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};
  constexpr Vector3 kAtTheOrigin{0.0f, 0.0f, 0.0f};
  EXPECT_TRUE(nanommo::InSight(figures[0], kAtTheOrigin));
  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kAtTheOrigin), &figures[0]);

  figures[0].position.z = -51.0f;
  EXPECT_FALSE(nanommo::InSight(figures[0], kAtTheOrigin));
  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kAtTheOrigin), nullptr);
}

TEST(Picking, PicksTheOpponentInADuelAsAMonster) {
  std::vector<nanommo::Figure> figures(3);
  figures[0].id = 7;
  figures[0].position = {0.0f, 0.0f, -4.0f};
  figures[1].id = 8;
  figures[1].position = {0.0f, 0.0f, -6.0f};
  figures[2].id = 8;
  figures[2].monster = true;
  figures[2].to = nanommo::protocol::MOTION_DEAD;
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};

  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere), nullptr);
  ASSERT_NE(nanommo::PickMonster(figures, ahead, kHere, {.opponent = 8}),
            nullptr);
  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere, {.opponent = 8}),
            &figures[1]);
  EXPECT_TRUE(nanommo::Picked(figures[1], 0, 8));
  EXPECT_FALSE(nanommo::Picked(figures[2], 0, 8));
  EXPECT_TRUE(nanommo::Picked(figures[2], 8, 0));
}

TEST(Picking, PicksOnlyNpcsNearEnoughToTalkTo) {
  const std::vector<nanommo::Figure> figures = {Npc(1, -10.0f, true)};
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};
  EXPECT_EQ(nanommo::PickNpc(figures, ahead, {0.0f, 0.0f, 0.0f}, kReach),
            nullptr);
  EXPECT_NE(nanommo::PickNpc(figures, ahead, {0.0f, 0.0f, -7.0f}, kReach),
            nullptr);
  EXPECT_NE(nanommo::PickNpc(figures, ahead, {0.0f, 0.0f, 0.0f}, 30.0f),
            nullptr);
}

TEST(Picking, FindsTheGroundUnderTheMouse) {
  const nanommo::Terrain board;
  const Ray down{.position = {0.0f, 10.0f, 10.0f},
                 .direction = Vector3Normalize({0.0f, -1.0f, -1.0f})};
  const std::optional<Vector3> ground = nanommo::PickGround(board, down);
  ASSERT_TRUE(ground);
  EXPECT_NEAR(ground->y, board.Height(ground->x, ground->z), 0.01f);
  EXPECT_NEAR(ground->z, 10.0f - (10.0f - ground->y), 0.01f);

  const Ray up{.position = {0.0f, 10.0f, 0.0f},
               .direction = {0.0f, 1.0f, 0.0f}};
  EXPECT_FALSE(nanommo::PickGround(board, up));
}

TEST(Picking, FindsTheGroundOfTheNextLandOverASeam) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const std::vector<nanommo::Terrain> tiles =
      nanommo::JoinedTerrainsOf(world, 1);
  const nanommo::WorldGround ground(tiles);
  for (std::size_t k = 0; k + 1 < tiles.size(); ++k) {
    const float seam = tiles[k + 1].corner().z;
    const std::vector<nanommo::Place>& road =
        tiles[k].shape().join.roads.back().through;
    const nanommo::Place over = *std::ranges::min_element(
        road, {}, [seam](nanommo::Place at) { return std::abs(at.z - seam); });
    for (const float side : {-1.0f, 1.0f}) {
      constexpr float kUp = 14.0f;
      constexpr float kPast = 15.0f;
      const Ray ray{.position = {over.x, kUp, seam + side * (kPast - kUp)},
                    .direction = Vector3Normalize({0.0f, -1.0f, side})};
      const Vector3 at =
          nanommo::PickGround(ground, ray).value_or(Vector3Zero());
      const nanommo::Terrain& land = ground.At(at.x, at.z);
      EXPECT_EQ(&land, &tiles[side < 0.0f ? k : k + 1]);
      EXPECT_NEAR(at.y, land.Height(at.x, at.z), 0.05f);
      EXPECT_TRUE(land.Walkable(land.Under(at.x, at.y, at.z))) << at.z;
    }
  }
}

TEST(Picking, PicksAPlayerInTheGuildAtWarWithYoursAsAMonster) {
  std::vector<nanommo::Figure> figures(2);
  figures[0].id = 7;
  figures[0].guild = "Iron Wolves";
  figures[0].position = {0.0f, 0.0f, -4.0f};
  figures[1].id = 8;
  figures[1].guild = "Stone Bears";
  figures[1].position = {0.0f, 0.0f, -6.0f};
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};

  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere), nullptr);
  EXPECT_FALSE(nanommo::Enemy(figures[0], {.guild = "Stone Bears"}));
  EXPECT_TRUE(nanommo::Enemy(figures[1], {.guild = "Stone Bears"}));
  EXPECT_EQ(
      nanommo::PickMonster(figures, ahead, kHere, {.guild = "Stone Bears"}),
      &figures[1]);
  figures[1].to = nanommo::protocol::MOTION_DEAD;
  EXPECT_EQ(
      nanommo::PickMonster(figures, ahead, kHere, {.guild = "Stone Bears"}),
      nullptr);
}

TEST(Picking, TellsWhoThePlayerMayAttack) {
  nanommo::Figure other;
  other.id = 7;
  other.guild = "Stone Bears";
  other.faction = 2;

  EXPECT_FALSE(nanommo::Enemy(other, {}));
  EXPECT_FALSE(nanommo::Enemy(
      other, {.opponent = 8, .guild = "Iron Wolves", .rival_of = 2}));
  EXPECT_TRUE(nanommo::Enemy(other, {.opponent = 7}));
  EXPECT_TRUE(nanommo::Enemy(other, {.guild = "Stone Bears"}));
  EXPECT_TRUE(nanommo::Enemy(other, {.rival_of = 1}));
  other.npc = true;
  EXPECT_FALSE(nanommo::Enemy(
      other, {.opponent = 7, .guild = "Stone Bears", .rival_of = 1}));
}

TEST(Picking, LeavesPeacefulMonstersToThePointer) {
  nanommo::Figure grazing;
  grazing.id = 4;
  grazing.monster = true;
  grazing.height = 3.0f;
  grazing.position = {0.0f, 0.0f, -5.0f};
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};
  EXPECT_NE(nanommo::PickMonster({grazing}, ahead, kHere), nullptr);

  grazing.peaceful = true;

  EXPECT_FALSE(nanommo::Attackable(grazing, {}));
  EXPECT_EQ(nanommo::PickMonster({grazing}, ahead, kHere), nullptr);
  const std::vector<nanommo::Figure> figures = {grazing};
  EXPECT_EQ(nanommo::PickAnyone(figures, ahead), figures.data());
}

TEST(Picking, FindsTheNearestFoeOnYourStorey) {
  nanommo::Figure you;
  you.you = true;
  you.id = 1;
  std::vector<nanommo::Figure> figures(4);
  for (std::size_t i = 0; i < figures.size(); ++i) {
    figures[i].id = static_cast<uint32_t>(i + 2);
    figures[i].monster = true;
    figures[i].position = {0.0f, 0.0f, 2.0f + 2.0f * static_cast<float>(i)};
  }
  figures[0].storey = 1;
  figures[1].to = nanommo::protocol::MOTION_DEAD;
  figures.push_back(you);

  EXPECT_EQ(nanommo::NearestFoe(figures, you, {}, 10.0f), &figures[2]);
  EXPECT_EQ(nanommo::NearestFoe(figures, you, {}, 5.0f), nullptr);
  figures[3].girth = 4.0f;
  EXPECT_EQ(nanommo::NearestFoe(figures, you, {}, 5.0f), &figures[3]);
}

TEST(Picking, FindsNoFoeInAPlayerAtPeace) {
  nanommo::Figure you;
  you.you = true;
  you.id = 1;
  std::vector<nanommo::Figure> figures(1);
  figures[0].id = 7;
  figures[0].position = {0.0f, 0.0f, 2.0f};

  EXPECT_EQ(nanommo::NearestFoe(figures, you, {}, 10.0f), nullptr);
  EXPECT_EQ(nanommo::NearestFoe(figures, you, {.opponent = 7}, 10.0f),
            &figures[0]);
}

TEST(Picking, PicksARivalInCampusMartiusAsAMonster) {
  std::vector<nanommo::Figure> figures(3);
  figures[0].id = 7;
  figures[0].faction = 1;
  figures[0].position = {0.0f, 0.0f, -4.0f};
  figures[1].id = 8;
  figures[1].faction = 3;
  figures[1].position = {0.0f, 0.0f, -6.0f};
  figures[2].id = 9;
  figures[2].position = {0.0f, 0.0f, -8.0f};
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};

  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere), nullptr);
  EXPECT_FALSE(nanommo::Enemy(figures[0], {.rival_of = 1}));
  EXPECT_TRUE(nanommo::Enemy(figures[1], {.rival_of = 1}));
  EXPECT_FALSE(nanommo::Enemy(figures[2], {.rival_of = 1}));
  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere, {.rival_of = 1}),
            &figures[1]);
  figures[1].you = true;
  EXPECT_FALSE(nanommo::Enemy(figures[1], {.rival_of = 1}));
}

TEST(Picking, LeavesOutAGuardianOfYourOwnInCampusMartius) {
  std::vector<nanommo::Figure> figures(3);
  for (std::size_t i = 0; i < figures.size(); ++i) {
    figures[i].id = static_cast<uint32_t>(i + 1);
    figures[i].monster = true;
    figures[i].position = {0.0f, 0.0f, -4.0f - 2.0f * static_cast<float>(i)};
  }
  figures[0].faction = 1;
  figures[1].faction = 3;
  const Ray ahead{.position = {0.0f, 0.5f, 0.0f},
                  .direction = {0.0f, 0.0f, -1.0f}};

  EXPECT_TRUE(nanommo::Ours(figures[0], 1));
  EXPECT_FALSE(nanommo::Ours(figures[1], 1));
  EXPECT_FALSE(nanommo::Ours(figures[2], 1));
  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere, {.rival_of = 1}),
            &figures[1]);
  EXPECT_FALSE(nanommo::Ours(figures[0], 0));
  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere), &figures[0]);
  EXPECT_EQ(nanommo::PickMonster(figures, ahead, kHere, {.rival_of = 3}),
            &figures[0]);
}
