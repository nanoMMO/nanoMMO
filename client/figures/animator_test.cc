#include "client/figures/animator.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace {
nanommo::protocol::World WorldWith(float x, float z, float yaw,
                                   nanommo::protocol::Motion motion) {
  nanommo::protocol::World world;
  world.set_you(1);
  nanommo::protocol::Player* player = world.add_players();
  player->set_id(1);
  player->set_name("alice");
  player->set_drawn_x(x);
  player->set_drawn_z(z);
  player->set_yaw(yaw);
  player->set_motion(motion);
  return world;
}

}  // namespace

TEST(Animator, BlendsIntoTheNextClip) {
  nanommo::Animator animator;
  animator.Update(WorldWith(0, 0, 0, nanommo::protocol::MOTION_WALK), 0.5f);

  auto figures =
      animator.Update(WorldWith(0, 0, 0, nanommo::protocol::MOTION_RUN), 0.1f);
  EXPECT_EQ(figures[0].from, nanommo::protocol::MOTION_WALK);
  EXPECT_EQ(figures[0].to, nanommo::protocol::MOTION_RUN);
  EXPECT_FLOAT_EQ(figures[0].from_time, 0.6f);
  EXPECT_FLOAT_EQ(figures[0].blend, 0.4f);

  figures =
      animator.Update(WorldWith(0, 0, 0, nanommo::protocol::MOTION_RUN), 0.2f);
  EXPECT_FLOAT_EQ(figures[0].to_time, 0.2f);
  EXPECT_EQ(figures[0].blend, 1.0f);
}

TEST(Animator, DrawsEachWhereTheWorldPutsThem) {
  nanommo::Animator animator;
  animator.Update(WorldWith(0, 0, 0, nanommo::protocol::MOTION_WALK), 0.0f);

  const auto world = WorldWith(1.0f, 0, 0, nanommo::protocol::MOTION_WALK);
  EXPECT_FLOAT_EQ(animator.Update(world, 1.0f / 60).at(0).position.x, 1.0f);
}

TEST(Animator, TurnsTheShortWayRound) {
  const float pi = std::numbers::pi_v<float>;
  nanommo::Animator animator;
  animator.Update(WorldWith(0, 0, pi - 0.1f, nanommo::protocol::MOTION_WALK),
                  0);

  const auto figures = animator.Update(
      WorldWith(0, 0, -pi + 0.1f, nanommo::protocol::MOTION_WALK), 0.1f);
  EXPECT_NEAR(figures[0].yaw, pi + 0.1f, 0.001f);
}

TEST(Animator, SetsOffInADashOnceTheFigureIsDrawnMoving) {
  constexpr float kFrame = 1.0f / 60.0f;
  const auto world = [](float x, uint32_t dashes, uint32_t you) {
    auto moved = WorldWith(x, 0, 0, nanommo::protocol::MOTION_IDLE);
    moved.set_you(you);
    moved.mutable_players(0)->set_dashes(dashes);
    return moved;
  };
  nanommo::Animator others;
  EXPECT_GT(others.Update(world(0, 4, 2), kFrame)[0].rush.since, 1.0f);
  for (int frame = 0; frame < 6; ++frame) {
    EXPECT_EQ(others.Update(world(0, 5, 2), kFrame)[0].rush.count, 0u);
  }
  EXPECT_EQ(others.Update(world(0.6f, 5, 2), kFrame)[0].rush.since, 0.0f);
  EXPECT_EQ(others.Update(world(1.1f, 5, 2), kFrame)[0].rush.count, 1u);

  nanommo::Animator own;
  own.Update(world(0, 0, 1), kFrame);
  EXPECT_EQ(own.Update(world(0, 1, 1), kFrame)[0].rush.since, 0.0f);
}

TEST(Animator, HeelsAPetAfterWhoWearsIt) {
  constexpr float kFrame = 1.0f / 60.0f;
  nanommo::Figure owner{.id = 1};
  nanommo::Figure pet;
  nanommo::Heel(pet, owner, kFrame);
  EXPECT_FLOAT_EQ(pet.position.z, -1.1f);
  EXPECT_EQ(pet.to, nanommo::protocol::MOTION_IDLE);

  owner.to = nanommo::protocol::MOTION_RUN;
  float fastest = 0.0f;
  for (int frame = 0; frame < 240; ++frame) {
    owner.position.z += nanommo::kRunSpeed * kFrame;
    const float was = pet.speed;
    nanommo::Heel(pet, owner, kFrame);
    fastest = std::max(fastest, pet.speed - was);
  }
  EXPECT_EQ(pet.to, nanommo::protocol::MOTION_RUN);
  EXPECT_NEAR(pet.speed, nanommo::kRunSpeed, 0.1f);
  EXPECT_NEAR(owner.position.z - pet.position.z, 1.1f, 0.15f);
  EXPECT_LT(fastest, 0.25f);

  owner.to = nanommo::protocol::MOTION_IDLE;
  for (int frame = 0; frame < 120; ++frame) {
    nanommo::Heel(pet, owner, kFrame);
    EXPECT_GT(owner.position.z - pet.position.z, 0.7f);
  }
  EXPECT_EQ(pet.to, nanommo::protocol::MOTION_IDLE);
  EXPECT_EQ(pet.speed, 0.0f);
}

TEST(Animator, HeelsAPetAfterAGallopingHorse) {
  constexpr float kFrame = 1.0f / 60.0f;
  nanommo::Figure owner{
      .id = 1, .riding = true, .to = nanommo::protocol::MOTION_RUN};
  nanommo::Figure pet;
  for (int frame = 0; frame < 600; ++frame) {
    owner.position.x += 6.2f * kFrame;
    owner.yaw = 0.5f * std::numbers::pi_v<float>;
    nanommo::Heel(pet, owner, kFrame);
    EXPECT_LT(owner.position.x - pet.position.x, 6.0f);
  }
  EXPECT_NEAR(pet.speed, 6.2f, 0.2f);
}

TEST(Animator, BringsAPetToTheHandThatPetsIt) {
  constexpr float kFrame = 1.0f / 60.0f;
  for (const float away : {2.0f, 1.1f, 0.3f}) {
    SCOPED_TRACE(away);
    nanommo::Figure owner{.id = 1, .pets = true};
    nanommo::Figure pet{.id = 1, .position = {0.0f, 0.0f, -away}};
    float turned = 0.0f;
    for (int frame = 0; frame < 90; ++frame) {
      nanommo::Heel(pet, owner, kFrame);
      const float was = turned;
      turned = nanommo::TurnToPet(owner, pet, turned, kFrame);
      EXPECT_LT(std::abs(turned - was), 0.2f);
    }
    EXPECT_TRUE(pet.petted);
    EXPECT_NEAR(pet.position.z, -0.8f, 0.13f);
    EXPECT_NEAR(std::cos(pet.yaw), 1.0f, 0.05f);
    EXPECT_NEAR(std::cos(turned - std::atan2(pet.position.x, pet.position.z)),
                1.0f, 0.001f);

    owner.pets = false;
    nanommo::Heel(pet, owner, kFrame);
    EXPECT_FALSE(pet.petted);
    EXPECT_TRUE(pet.from_petted);
    for (int frame = 0; frame < 60; ++frame) {
      turned = nanommo::TurnToPet(owner, pet, turned, kFrame);
    }
    EXPECT_NEAR(std::cos(turned), 1.0f, 0.01f);
  }
}

TEST(Animator, KeepsAPetOutOfDeepWater) {
  EXPECT_TRUE(nanommo::PetWades(true, 0.0f));
  EXPECT_TRUE(nanommo::PetWades(true, 0.2f));
  EXPECT_FALSE(nanommo::PetWades(true, 0.3f));
  EXPECT_FALSE(nanommo::PetWades(false, 0.2f));
  EXPECT_TRUE(nanommo::PetWades(false, 0.05f));
}

TEST(Animator, KeepsPlayersAndMonstersApart) {
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_IDLE);
  nanommo::protocol::Monster* monster = world.add_monsters();
  monster->set_id(1);
  monster->set_kind(1);
  nanommo::Content content;
  content.monsters =
      *nanommo::ParseMonsters(R"pb(kinds { id: 1 name: "Skeleton" })pb");

  const auto figures = nanommo::Animator(content).Update(world, 0.1f);
  ASSERT_EQ(figures.size(), 2u);
  EXPECT_FALSE(figures[0].monster);
  EXPECT_TRUE(figures[1].monster);
  EXPECT_EQ(figures[1].name, "Skeleton");
}

TEST(Animator, DressesAnNpcAsItsKind) {
  nanommo::protocol::World world;
  nanommo::protocol::Npc* npc = world.add_npcs();
  npc->set_id(1);
  npc->set_kind(1);
  nanommo::Content content;
  content.npcs = *nanommo::ParseNpcs(R"pb(
    kinds {
      id: 1
      name: "Guard"
      look {
        color: 0x3E6FD8FF
        skin: 0xF1C49CFF
        hair_color: 0x1C181AFF
        hair: 3
        weapon: 1
        wearing: [ 4, 5 ]
      }
    }
  )pb");

  const auto figures = nanommo::Animator(content).Update(world, 0.1f);
  ASSERT_EQ(figures.size(), 1u);
  EXPECT_TRUE(figures[0].npc);
  EXPECT_EQ(figures[0].name, "Guard");
  ASSERT_TRUE(figures[0].features.has_value());
  EXPECT_EQ(figures[0].features->skin, 0xF1C49CFFu);
  EXPECT_EQ(figures[0].features->hair_color, 0x1C181AFFu);
  EXPECT_EQ(figures[0].features->hair, 3);
  EXPECT_EQ(figures[0].weapon, 1u);
  EXPECT_EQ(figures[0].wearing, (std::vector<uint32_t>{4, 5}));
}

TEST(Animator, MarksPlayersAndHeraldsWithTheirFactions) {
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_IDLE);
  world.mutable_players(0)->set_faction(2);
  nanommo::protocol::Player* bob = world.add_players();
  bob->set_id(2);
  bob->set_name("bob");
  nanommo::protocol::Npc* herald = world.add_npcs();
  herald->set_id(1);
  herald->set_kind(8);
  nanommo::protocol::Npc* guard = world.add_npcs();
  guard->set_id(2);
  guard->set_kind(1);
  nanommo::Content content;
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 1 name: "Concordia" color: 0x4A90E2FF herald: 7 }
    factions { id: 2 name: "Fortuna" color: 0xE8C547FF herald: 8 }
  )pb");

  const auto figures = nanommo::Animator(content).Update(world, 0.1f);
  ASSERT_EQ(figures.size(), 4u);
  EXPECT_EQ(figures[0].faction, 2u);
  EXPECT_EQ(figures[0].faction_color.r, 0xE8);
  EXPECT_EQ(figures[0].faction_color.b, 0x47);
  EXPECT_EQ(figures[1].faction, 0u);
  EXPECT_EQ(figures[1].faction_color.a, 0);
  EXPECT_TRUE(figures[2].npc);
  EXPECT_EQ(figures[2].faction, 2u);
  EXPECT_EQ(figures[3].faction, 0u);
}

TEST(Animator, DrawsAGuardianInItsFactionsColours) {
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_IDLE);
  nanommo::protocol::Monster* guardian = world.add_monsters();
  guardian->set_id(9);
  guardian->set_kind(1);
  guardian->set_faction(2);
  nanommo::protocol::Monster* warden = world.add_monsters();
  warden->set_id(10);
  warden->set_kind(1);
  nanommo::Content content;
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 2 name: "Fortuna" color: 0xE8C547FF herald: 8 }
  )pb");
  content.monsters = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Warden"
      look { tint: 0xC8924EFF }
    }
  )pb");

  const auto figures = nanommo::Animator(content).Update(world, 0.1f);
  ASSERT_EQ(figures.size(), 3u);
  EXPECT_EQ(figures[1].faction, 2u);
  EXPECT_EQ(figures[1].color.r, 0xE8);
  EXPECT_EQ(figures[1].color.b, 0x47);
  EXPECT_EQ(figures[2].faction, 0u);
  EXPECT_EQ(figures[2].color.r, 0xC8);
}

TEST(Animator, DrawsATowerInItsFactionsColours) {
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_IDLE);
  nanommo::protocol::Monster* tower = world.add_monsters();
  tower->set_id(9);
  tower->set_kind(7);
  tower->set_faction(2);
  nanommo::Content content;
  content.factions = *nanommo::ParseFactions(R"pb(
    factions { id: 2 name: "Fortuna" color: 0xE8C547FF herald: 8 }
  )pb");
  content.monsters = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 7
      name: "Tower"
      look { tower: true height: 6 }
    }
  )pb");

  const auto figures = nanommo::Animator(content).Update(world, 0.1f);
  ASSERT_EQ(figures.size(), 2u);
  EXPECT_TRUE(figures[1].tower);
  EXPECT_FALSE(figures[0].tower);
  EXPECT_FLOAT_EQ(figures[1].height, 6.0f);
  EXPECT_EQ(figures[1].color.r, 0xE8);
}

TEST(Animator, WalksAnNpcAndTurnsItToAPlayer) {
  nanommo::protocol::World world;
  nanommo::protocol::Npc* npc = world.add_npcs();
  npc->set_id(1);
  const nanommo::Content content;
  nanommo::Animator animator(content);
  const auto pass = [&](float seconds) {
    nanommo::Figure figure;
    for (float at = 0.0f; at < seconds; at += 0.05f) {
      figure = animator.Update(world, 0.05f)[0];
    }
    return figure;
  };
  EXPECT_EQ(pass(1.0f).to, nanommo::protocol::MOTION_IDLE);
  EXPECT_FALSE(pass(0.1f).stopped);

  npc->set_to_z_cm(200);
  npc->set_arrives_in(2000);
  const nanommo::Figure walking = pass(1.0f);
  EXPECT_EQ(walking.to, nanommo::protocol::MOTION_WALK);
  EXPECT_FLOAT_EQ(walking.blend, 1.0f);
  EXPECT_NEAR(walking.to_time, 1.0f / nanommo::kWalkSpeed, 0.05f);

  npc->clear_arrives_in();
  npc->set_heeds(7);
  npc->set_yaw(2.0f);
  const nanommo::Figure turning = pass(0.2f);
  EXPECT_GT(turning.yaw, 0.3f);
  EXPECT_LT(turning.yaw, 1.5f);
  EXPECT_GT(turning.glance, 0.2f);
  EXPECT_EQ(turning.to, nanommo::protocol::MOTION_WALK);
  const nanommo::Figure facing = pass(2.0f);
  EXPECT_FLOAT_EQ(facing.yaw, 2.0f);
  EXPECT_NEAR(facing.glance, 0.0f, 0.01f);
  EXPECT_EQ(facing.to, nanommo::protocol::MOTION_IDLE);
  EXPECT_FLOAT_EQ(facing.heed, 1.0f);
  EXPECT_TRUE(facing.stopped);
}

TEST(Animator, KnowsWhichQuestsAnNpcGives) {
  nanommo::protocol::World world;
  nanommo::protocol::Npc* npc = world.add_npcs();
  npc->set_id(1);
  npc->set_kind(4);
  nanommo::Content content;
  content.quests = *nanommo::ParseQuests(R"pb(
    quests {
      id: 1
      giver: 1
      kill { monster: 1 count: 3 }
    }
    quests {
      id: 2
      giver: 4
      kill { monster: 2 count: 5 }
    }
  )pb");

  const auto figures = nanommo::Animator(content).Update(world, 0.1f);
  ASSERT_EQ(figures.size(), 1u);
  EXPECT_EQ(figures[0].quests, (std::vector<uint32_t>{2}));
}

TEST(Animator, KnowsWhichQuestsAskForAnNpcInTheirLand) {
  nanommo::protocol::World world;
  nanommo::protocol::Npc* npc = world.add_npcs();
  npc->set_id(1);
  npc->set_kind(5);
  nanommo::Content content;
  content.quests = *nanommo::ParseQuests(R"pb(
    quests {
      id: 4
      giver: 5
      land: "Meadows"
      meet { npc: 5 text: "Hello!" }
      meet { npc: 1 text: "Mind the gate." }
    }
  )pb");
  nanommo::Animator animator(content);

  world.set_land(nanommo::LandNamed("Meadows"));
  EXPECT_EQ(animator.Update(world, 0.1f)[0].meets, (std::vector<uint32_t>{4}));
  EXPECT_EQ(animator.Update(world, 0.1f)[0].quests, (std::vector<uint32_t>{4}));
  world.set_land(nanommo::LandNamed("Ashlands"));
  EXPECT_TRUE(animator.Update(world, 0.1f)[0].meets.empty());
  EXPECT_TRUE(animator.Update(world, 0.1f)[0].quests.empty());
}

TEST(Animator, StartsASkillAgainWhenItsCastAgain) {
  nanommo::Animator animator;
  nanommo::protocol::World world;
  nanommo::protocol::Player* player = world.add_players();
  player->set_id(1);
  player->set_motion(nanommo::protocol::MOTION_SKILL);
  player->set_skill(5);
  player->set_casts(1);
  animator.Update(world, 0.0f);
  EXPECT_FLOAT_EQ(animator.Update(world, 1.5f)[0].to_time, 1.5f);

  player->set_casts(2);
  EXPECT_FLOAT_EQ(animator.Update(world, 0.1f)[0].to_time, 0.0f);
}

TEST(Animator, StandsAfreshOnceAnEmoteEnds) {
  nanommo::Animator animator;
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_IDLE);
  nanommo::protocol::Player* player = world.mutable_players(0);
  animator.Update(world, 1.0f);
  player->set_emote(2);
  player->set_casts(1);
  nanommo::Figure figure = animator.Update(world, 0.1f)[0];
  EXPECT_EQ(figure.emote, 2u);
  EXPECT_EQ(figure.from_emote, 0u);
  figure = animator.Update(world, 1.5f)[0];
  EXPECT_FLOAT_EQ(figure.to_time, 1.5f);

  player->set_emote(0);
  figure = animator.Update(world, 0.1f)[0];
  EXPECT_EQ(figure.emote, 0u);
  EXPECT_EQ(figure.from_emote, 2u);
  EXPECT_EQ(figure.from, nanommo::protocol::MOTION_IDLE);
  EXPECT_FLOAT_EQ(figure.from_time, 1.6f);
  EXPECT_FLOAT_EQ(figure.to_time, 0.0f);
  EXPECT_FLOAT_EQ(figure.blend, 0.0f);

  figure = animator.Update(world, 0.5f)[0];
  EXPECT_FLOAT_EQ(figure.to_time, 0.5f);
  EXPECT_EQ(figure.blend, 1.0f);
}

namespace {

nanommo::Content WithFishing() {
  nanommo::Content content;
  content.skills.fishing.set_cast(17);
  content.skills.fishing.set_wait(18);
  content.skills.fishing.set_bite(19);
  content.skills.fishing.set_reel(20);
  return content;
}

nanommo::Figure After(nanommo::Animator& animator,
                      const nanommo::protocol::World& world, float seconds) {
  nanommo::Figure figure;
  for (float t = 0.0f; t < seconds; t += 0.05f) {
    figure = animator.Update(world, 0.05f).at(0);
  }
  return figure;
}

}  // namespace

TEST(Animator, StowsWhatAPlayerHasntUsedAndDrawsItForASkill) {
  nanommo::Animator animator(WithFishing());
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_SKILL);
  world.mutable_players(0)->set_skill(5);
  EXPECT_EQ(After(animator, world, 0.4f).stows[0].share, 0.0f);

  world.mutable_players(0)->set_motion(nanommo::protocol::MOTION_RUN);
  EXPECT_EQ(After(animator, world, 5.5f).stows[0].share, 0.0f);
  EXPECT_EQ(After(animator, world, 2.0f).stows[0].share, 1.0f);

  world.mutable_players(0)->set_motion(nanommo::protocol::MOTION_SKILL);
  EXPECT_EQ(After(animator, world, 0.3f).stows[0].share, 0.0f);
}

TEST(Animator, KeepsAWeaponOutWhileAPlayerIsHit) {
  nanommo::Animator animator(WithFishing());
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_SKILL);
  world.mutable_players(0)->set_skill(5);
  world.mutable_players(0)->set_max_health(100);
  world.mutable_players(0)->set_health(100);
  After(animator, world, 0.4f);
  world.mutable_players(0)->set_motion(nanommo::protocol::MOTION_IDLE);
  for (int blow = 1; blow <= 4; ++blow) {
    world.mutable_players(0)->set_health(100 - blow);
    EXPECT_EQ(After(animator, world, 4.0f).stows[0].share, 0.0f);
  }
}

TEST(Animator, TakesTheRodToFishAndLeavesTheOtherHandAtRest) {
  nanommo::Animator animator(WithFishing());
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_SKILL);
  world.mutable_players(0)->set_skill(17);
  const nanommo::Figure figure = After(animator, world, 0.4f);
  EXPECT_EQ(figure.stows[0].share, 0.0f);
  EXPECT_EQ(figure.stows[1].share, 1.0f);
}

TEST(Animator, MeetsPlayersWithTheirWeaponsAwayAndMonstersWithThemDrawn) {
  nanommo::protocol::World world =
      WorldWith(0, 0, 0, nanommo::protocol::MOTION_IDLE);
  nanommo::protocol::Monster* monster = world.add_monsters();
  monster->set_id(1);
  monster->set_kind(1);
  nanommo::Animator animator(WithFishing());
  std::vector<nanommo::Figure> figures = animator.Update(world, 0.05f);
  EXPECT_TRUE(figures.at(0).stows[0].hung());
  for (int frame = 0; frame < 200; ++frame) {
    figures = animator.Update(world, 0.05f);
  }
  EXPECT_EQ(figures.at(1).stows[0].share, 0.0f);
}

TEST(Animator, AimsAMonsterAtThePlayerItFacesUntilTheHit) {
  nanommo::Content content;
  content.monsters = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Skeleton"
      fight { swing_ms: 1000 hit_ms: 500 reach: 2 }
    }
  )pb");
  nanommo::Animator animator(content);
  nanommo::protocol::World world =
      WorldWith(0, 1.5f, 0, nanommo::protocol::MOTION_IDLE);
  nanommo::protocol::Player* other = world.add_players();
  other->set_id(2);
  other->set_drawn_x(1.0f);
  other->set_drawn_z(0.5f);
  nanommo::protocol::Monster* monster = world.add_monsters();
  monster->set_id(1);
  monster->set_kind(1);
  monster->set_motion(nanommo::protocol::MOTION_ATTACK);
  const auto aim = [&](float seconds) {
    return animator.Update(world, seconds).back().aim;
  };

  ASSERT_TRUE(aim(0.0f).has_value());
  EXPECT_FLOAT_EQ(aim(0.1f)->z, 1.5f);
  world.mutable_players(0)->set_drawn_z(1.8f);
  EXPECT_FLOAT_EQ(aim(0.2f)->z, 1.8f);
  world.mutable_players(0)->set_drawn_z(2.5f);
  EXPECT_FLOAT_EQ(aim(0.3f)->z, 1.8f);
  EXPECT_FLOAT_EQ(aim(0.5f)->z, 2.5f);

  world.mutable_players(0)->set_drawn_z(9.0f);
  EXPECT_FLOAT_EQ(aim(0.2f)->z, 9.0f);
  EXPECT_FLOAT_EQ(aim(0.8f)->x, 1.0f);
  world.mutable_players(1)->set_motion(nanommo::protocol::MOTION_DEAD);
  EXPECT_FALSE(aim(1.0f).has_value());
}

TEST(Animator, AimsATowerAtTheTargetThatTheServerSends) {
  nanommo::Content content;
  content.monsters = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Tower"
      fight { swing_ms: 1000 hit_ms: 500 reach: 9 }
      look { tower: true }
    }
  )pb");
  nanommo::Animator animator(content);
  nanommo::protocol::World world =
      WorldWith(0, 1.5f, 0, nanommo::protocol::MOTION_IDLE);
  nanommo::protocol::Player* other = world.add_players();
  other->set_id(2);
  other->set_drawn_x(4.0f);
  other->set_drawn_z(3.0f);
  nanommo::protocol::Monster* tower = world.add_monsters();
  tower->set_id(1);
  tower->set_kind(1);
  tower->set_motion(nanommo::protocol::MOTION_ATTACK);
  tower->set_target(2);
  const auto aim = [&](float seconds) {
    return animator.Update(world, seconds).back().aim;
  };

  EXPECT_FLOAT_EQ(aim(0.0f)->x, 4.0f);
  EXPECT_FLOAT_EQ(aim(0.3f)->x, 4.0f);
  tower->set_target(1);
  EXPECT_FLOAT_EQ(aim(0.4f)->x, 4.0f);
  EXPECT_FLOAT_EQ(aim(0.4f)->z, 1.5f);
}

TEST(Animator, PlaysTheMoveOfAMonstersSkillAndLeavesItSlowly) {
  nanommo::Content content;
  content.monsters = *nanommo::ParseMonsters(R"pb(
    kinds {
      id: 1
      name: "Skeleton"
      look { swing: 1 }
      skills {
        id: 4
        name: "Sweep"
        shape: CIRCLE
        size: 3
        telegraph_ms: 1000
        range: 2
        cooldown_ms: 9000
      }
      skills {
        id: 9
        name: "Slam"
        shape: CIRCLE
        size: 3
        telegraph_ms: 1000
        range: 2
        cooldown_ms: 9000
      }
    }
  )pb");
  content.skills.by_id[1].mutable_look()->add_casts()->set_name("Roar");
  content.skills.by_id[1].mutable_look()->add_casts()->set_name("Slam");
  nanommo::Animator animator(content);
  nanommo::protocol::World world;
  nanommo::protocol::Monster* monster = world.add_monsters();
  monster->set_id(1);
  monster->set_kind(1);
  monster->set_motion(nanommo::protocol::MOTION_SKILL);
  monster->set_skill(9);
  EXPECT_EQ(animator.Update(world, 0.1f).at(0).to_skill, 2u);
  monster->set_skill(4);
  EXPECT_EQ(animator.Update(world, 0.1f).at(0).to_skill, 0u);
  monster->set_skill(9);
  animator.Update(world, 0.1f);

  monster->set_motion(nanommo::protocol::MOTION_IDLE);
  const nanommo::Figure leaves = animator.Update(world, 0.3f).at(0);
  EXPECT_EQ(leaves.from_skill, 2u);
  EXPECT_FLOAT_EQ(leaves.blend, 0.5f);
}

namespace {

const nanommo::Terrain& Meadows() {
  static const auto* const terrain = new nanommo::Terrain(
      1 + nanommo::Lands()[0].seed,
      nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0));
  return *terrain;
}

nanommo::Figure Swum(nanommo::Animator& animator, float x, float height,
                     nanommo::protocol::Motion motion, float seconds) {
  nanommo::protocol::World world = WorldWith(x, 20.0f, 0.0f, motion);
  world.mutable_players(0)->set_drawn_height(height);
  nanommo::Figure figure;
  for (float at = 0.0f; at < seconds; at += 0.05f) {
    figure = animator.Update(world, 0.05f, &Meadows()).at(0);
  }
  return figure;
}

}  // namespace

TEST(Animator, AimsAMonsterUpAndDownASlope) {
  const nanommo::Terrain& terrain = Meadows();
  const auto rises = [&](float x) {
    return terrain.Height(x, 61.5f) - terrain.Height(x, 60.0f);
  };
  float up = -90.0f;
  while (up < 90.0f && rises(up) < 0.2f) {
    up += 1.0f;
  }
  float down = -90.0f;
  while (down < 90.0f && rises(down) > -0.2f) {
    down += 1.0f;
  }
  for (const float x : {up, down}) {
    ASSERT_LT(x, 90.0f);
    nanommo::Content content;
    content.monsters = *nanommo::ParseMonsters(R"pb(
      kinds {
        id: 1
        name: "Skeleton"
        fight { swing_ms: 1000 hit_ms: 500 reach: 2 }
      }
    )pb");
    nanommo::Animator animator(content);
    nanommo::protocol::World world =
        WorldWith(x, 61.5f, 0, nanommo::protocol::MOTION_IDLE);
    nanommo::protocol::Monster* monster = world.add_monsters();
    monster->set_id(1);
    monster->set_kind(1);
    monster->set_drawn_x(x);
    monster->set_drawn_z(60.0f);
    monster->set_motion(nanommo::protocol::MOTION_ATTACK);
    const nanommo::Figure figure =
        animator.Update(world, 0.05f, &terrain).back();
    ASSERT_TRUE(figure.aim.has_value());
    EXPECT_FLOAT_EQ(figure.aim->y, rises(x));
  }
}

TEST(Animator, TellsWadingSwimmingAndDivingApart) {
  using nanommo::Swim;
  nanommo::Animator animator;
  const auto idle = nanommo::protocol::MOTION_IDLE;
  nanommo::Figure figure = Swum(animator, 0.0f, 0.0f, idle, 0.05f);
  EXPECT_EQ(figure.depth, 0.0f);
  EXPECT_EQ(figure.swim, Swim::kNone);
  EXPECT_EQ(figure.afloat, 0.0f);
  figure = Swum(animator, -43.5f, 0.0f, idle, 0.05f);
  EXPECT_GT(figure.depth, 0.0f);
  EXPECT_EQ(figure.swim, Swim::kNone);
  figure = Swum(animator, -53.0f, 0.0f, idle, 0.05f);
  EXPECT_FLOAT_EQ(figure.depth, 1.3f);
  EXPECT_EQ(figure.swim, Swim::kSurface);
  EXPECT_EQ(figure.afloat, 1.0f);
  EXPECT_FALSE(figure.lava);
  figure = Swum(animator, -53.0f, -0.9f, idle, 0.05f);
  EXPECT_FLOAT_EQ(figure.depth, 2.2f);
  EXPECT_FLOAT_EQ(figure.elevation, -0.9f);
  EXPECT_EQ(figure.swim, Swim::kUnder);
}

TEST(Animator, TipsASwimmerForwardAndADiverHeadFirst) {
  nanommo::Animator animator;
  const auto pitch = [](const nanommo::Figure& figure) {
    return nanommo::StrokeOf(figure).pitch * 180.0f / std::numbers::pi_v<float>;
  };
  const nanommo::Figure still =
      Swum(animator, -53.0f, 0.0f, nanommo::protocol::MOTION_IDLE, 1.0f);
  EXPECT_LT(pitch(still), 20.0f);
  const nanommo::Figure ahead =
      Swum(animator, -53.0f, 0.0f, nanommo::protocol::MOTION_RUN, 1.0f);
  EXPECT_NEAR(pitch(ahead), 83.0f, 1.0f);
  EXPECT_GT(ahead.strokes, still.strokes);
  const nanommo::Figure under =
      Swum(animator, -53.0f, -0.6f, nanommo::protocol::MOTION_RUN, 2.0f);
  EXPECT_NEAR(pitch(under), 90.0f, 5.0f);
  nanommo::Figure down;
  for (float height = 0.0f; height > -1.1f; height -= 0.06f) {
    down =
        Swum(animator, -53.0f, height, nanommo::protocol::MOTION_IDLE, 0.04f);
  }
  EXPECT_LT(down.climb, -0.9f);
  EXPECT_GT(pitch(down), 130.0f);
}

TEST(Animator, CrawlsFastAtTheSurfaceAndKicksUnderIt) {
  nanommo::Animator animator;
  const auto stroke = [&animator](float height, nanommo::protocol::Motion to) {
    return nanommo::StrokeOf(Swum(animator, -53.0f, height, to, 2.0f));
  };
  const nanommo::Stroke slow = stroke(0.0f, nanommo::protocol::MOTION_WALK);
  EXPECT_NEAR(slow.share, 1.0f, 0.01f);
  EXPECT_NEAR(slow.crawl, 0.0f, 0.01f);
  EXPECT_NEAR(slow.dive, 0.0f, 0.01f);
  const nanommo::Stroke fast = stroke(0.0f, nanommo::protocol::MOTION_RUN);
  EXPECT_NEAR(fast.crawl, 1.0f, 0.01f);
  EXPECT_NEAR(fast.dive, 0.0f, 0.01f);
  EXPECT_GT(fast.lift, slow.lift);
  const nanommo::Stroke under = stroke(-0.9f, nanommo::protocol::MOTION_RUN);
  EXPECT_NEAR(under.crawl, 0.0f, 0.01f);
  EXPECT_NEAR(under.dive, 1.0f, 0.01f);
}

TEST(Animator, DriesFromTheWaterlineOfTheWade) {
  nanommo::Animator animator;
  const auto idle = nanommo::protocol::MOTION_IDLE;
  EXPECT_EQ(Swum(animator, 0.0f, 0.0f, idle, 0.05f).wet, 0.0f);
  const nanommo::Figure wading = Swum(animator, -43.5f, 0.0f, idle, 0.05f);
  EXPECT_EQ(wading.wet, 1.0f);
  EXPECT_FLOAT_EQ(wading.soaked, wading.depth);
  EXPECT_GT(Swum(animator, -53.0f, 0.0f, idle, 0.05f).soaked, 1.8f);
  const nanommo::Figure ashore = Swum(animator, 0.0f, 0.0f, idle, 5.0f);
  EXPECT_NEAR(ashore.wet, 0.75f, 0.02f);
  EXPECT_GT(ashore.soaked, 1.8f);
  const nanommo::Figure dry = Swum(animator, 0.0f, 0.0f, idle, 20.0f);
  EXPECT_EQ(dry.wet, 0.0f);
  EXPECT_EQ(dry.soaked, 0.0f);
  EXPECT_EQ(dry.charred, 0.0f);
}

TEST(Animator, PutsTheWeaponsOnTheBackInDeepWater) {
  nanommo::Animator animator;
  const auto idle = nanommo::protocol::MOTION_IDLE;
  Swum(animator, 0.0f, 0.0f, nanommo::protocol::MOTION_ATTACK, 1.0f);
  EXPECT_FALSE(Swum(animator, 0.0f, 0.0f, idle, 1.0f).stows[0].hung());
  EXPECT_TRUE(Swum(animator, -53.0f, 0.0f, idle, 1.0f).stows[0].hung());
}

namespace {

class WingedTest : public testing::Test {
 protected:
  WingedTest()
      : terrain_(1 + nanommo::Lands()[0].seed,
                 nanommo::ShapeOf(*nanommo::ReadWorld(NANOMMO_CONTENT), 0)) {}

  static nanommo::Figure Rider(uint32_t id) {
    nanommo::Figure rider;
    rider.id = id;
    rider.to = nanommo::protocol::MOTION_IDLE;
    return rider;
  }

  void Fly(nanommo::Figure& rider, float seconds, float climb) const {
    constexpr float kFrame = 1.0f / 60.0f;
    for (float t = 0.0f; t < seconds; t += kFrame) {
      rider.elevation = std::max(rider.elevation + climb * kFrame, 0.0f);
      nanommo::Soar(rider, terrain_, kFrame, true);
    }
  }

  nanommo::Terrain terrain_;
};

}  // namespace

TEST_F(WingedTest, BeatsItsWingsToHoldItsHeightAndFasterToClimb) {
  nanommo::Figure rider = Rider(1);
  Fly(rider, 2.0f, 4.0f);
  const float climbs = rider.leap.pace;
  EXPECT_GT(rider.leap.beating, 0.9f);

  Fly(rider, 2.0f, 0.0f);
  const float was = rider.leap.beats;
  Fly(rider, 4.0f, 0.0f);
  EXPECT_GT(rider.leap.beats, was + 2.0f);
  EXPECT_GT(rider.leap.beating, 0.5f);
  EXPECT_LT(rider.leap.pace, climbs);
}

TEST_F(WingedTest, HoldsItsWingsStillToSinkAndNowAndThenOnTheLevel) {
  nanommo::Figure rider = Rider(1);
  Fly(rider, 4.0f, 4.0f);
  Fly(rider, 1.5f, -4.0f);
  EXPECT_LT(rider.leap.beating, 0.05f);

  rider.to = nanommo::protocol::MOTION_RUN;
  float least = 1.0f;
  float most = 0.0f;
  for (int i = 0; i < 60; ++i) {
    Fly(rider, 0.1f, 0.0f);
    least = std::min(least, rider.leap.beating);
    most = std::max(most, rider.leap.beating);
  }
  EXPECT_LT(least, 0.05f);
  EXPECT_GT(most, 0.7f);
}

TEST_F(WingedTest, BeatsOutOfStepWithOtherRiders) {
  nanommo::Figure first = Rider(1);
  nanommo::Figure second = Rider(2);
  Fly(first, 3.0f, 3.0f);
  Fly(second, 3.0f, 3.0f);
  const float apart = std::abs(first.leap.beats - second.leap.beats);
  EXPECT_GT(std::min(apart, 1.0f - apart), 0.2f);
}

TEST_F(WingedTest, FoldsItsWingsOverASecondAfterALanding) {
  nanommo::Figure rider = Rider(1);
  Fly(rider, 1.0f, 4.0f);
  EXPECT_EQ(rider.leap.open, 1.0f);
  rider.elevation = 0.0f;
  Fly(rider, 0.5f, 0.0f);
  EXPECT_NEAR(rider.leap.open, 0.5f, 0.05f);
  Fly(rider, 0.6f, 0.0f);
  EXPECT_EQ(rider.leap.open, 0.0f);
}
