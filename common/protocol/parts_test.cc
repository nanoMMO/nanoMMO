#include "common/protocol/parts.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <tuple>
#include <vector>

#include "gtest/gtest.h"

#include "common/protocol/positions.h"

namespace {
nanommo::protocol::World MakeWorld(int players, int64_t sent,
                                   int32_t shift_cm = 0) {
  nanommo::protocol::World world;
  world.set_sent(sent);
  for (int i = 1; i <= players; ++i) {
    nanommo::protocol::Player* player = world.add_players();
    player->set_id(static_cast<uint32_t>(i));
    player->set_name("bot" + std::to_string(i));
    player->set_x_cm(i * 100 + shift_cm);
    player->set_z_cm(i * 100);
    player->set_yaw(1.25f);
    player->set_motion(nanommo::protocol::MOTION_RUN);
  }
  return world;
}

constexpr std::size_t kOwn = 436;

std::vector<std::string> Split(const nanommo::protocol::World& world,
                               nanommo::Origin origin = {}) {
  std::deque<std::string> unplaced;
  std::vector<nanommo::Piece> pieces;
  for (const nanommo::protocol::Player& player : world.players()) {
    pieces.push_back(nanommo::Placed(
        player, unplaced.emplace_back(nanommo::Unplaced(player))));
  }
  for (const nanommo::protocol::Monster& monster : world.monsters()) {
    pieces.push_back(nanommo::Placed(
        monster, unplaced.emplace_back(nanommo::Unplaced(monster))));
  }
  std::vector<std::string> parts =
      nanommo::Split(pieces, origin, world.sent(), kOwn);
  nanommo::protocol::World own;
  own.mutable_origin()->set_x_cm(origin.x_cm);
  own.mutable_origin()->set_z_cm(origin.z_cm);
  for (std::string& part : parts) {
    part += own.SerializeAsString();
  }
  return parts;
}

nanommo::protocol::World Parse(const std::string& bytes) {
  nanommo::protocol::World world;
  EXPECT_TRUE(world.ParseFromString(bytes));
  return world;
}

}  // namespace

TEST(Parts, SplitsAWorldIntoDatagrams) {
  const std::vector<std::string> parts =
      Split(MakeWorld(200, 1'800'000'000'000'000));

  ASSERT_GT(parts.size(), 1u);
  nanommo::protocol::World you;
  you.set_you(4'000'000'000);
  you.set_experience(4'000'000'000);
  you.set_next_level(4'000'000'000);
  you.set_seed(4'000'000'000);
  you.set_land(4'000'000'000);
  you.set_joined(true);
  you.set_respawn(4'000'000'000);
  you.mutable_crafting()->set_recipe(4'000'000'000);
  you.mutable_crafting()->set_done(4'000'000'000);
  you.mutable_battle()->set_left(4'000'000'000);
  for (uint32_t faction = 1; faction <= 3; ++faction) {
    (*you.mutable_battle()->mutable_kills())[faction] = 4'000'000'000;
  }
  for (uint32_t point = 1; point <= 4; ++point) {
    (*you.mutable_battle()->mutable_points())[point] = 3;
  }
  for (uint32_t faction = 1; faction <= 3; ++faction) {
    (*you.mutable_battle()->mutable_score())[faction] = 4'000'000'000;
    (*you.mutable_battle()->mutable_towers())[faction] = 3;
  }
  for (uint32_t skill = 1; skill <= 9; ++skill) {
    (*you.mutable_cooldowns())[skill] = 4'000'000'000;
  }
  you.mutable_game_master()->set_invisible(true);
  you.mutable_game_master()->set_invincible(true);
  you.mutable_origin()->set_x_cm(-2'000'000'000);
  you.mutable_origin()->set_z_cm(-2'000'000'000);
  EXPECT_LE(you.ByteSizeLong(), kOwn);
  int players = 0;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    EXPECT_LE(parts[i].size() + you.ByteSizeLong(), nanommo::kMaxDatagramSize);
    const nanommo::protocol::World part = Parse(parts[i]);
    EXPECT_EQ(part.part(), i);
    EXPECT_EQ(part.parts(), parts.size());
    EXPECT_EQ(part.sent(), 1'800'000'000'000'000);
    players += part.players_size();
  }
  EXPECT_EQ(players, 200);
}

TEST(Parts, LeavesThePlayersOfALostPartWhereTheyWere) {
  nanommo::protocol::World first = MakeWorld(200, 1);
  for (uint32_t id = 1; id <= 3; ++id) {
    first.add_monsters()->set_id(id);
  }
  nanommo::Parts assembled;
  for (const std::string& part : Split(first)) {
    assembled.Add(Parse(part));
  }
  const std::vector<std::string> next = Split(MakeWorld(200, 2, 50));
  for (std::size_t i = 1; i < next.size(); ++i) {
    assembled.Add(Parse(next[i]));
  }

  const nanommo::protocol::World result = assembled.world();
  ASSERT_EQ(result.players_size(), 200);
  EXPECT_EQ(result.players(0).x_cm(), 100);
  EXPECT_EQ(result.players(199).x_cm(), 20'050);
  EXPECT_EQ(result.monsters_size(), 3);
}

TEST(Parts, DropsPlayersWhoLeftAndPartsThatArriveLate) {
  nanommo::Parts assembled;
  assembled.Add(MakeWorld(3, 1));
  assembled.Add(MakeWorld(2, 3));
  assembled.Add(MakeWorld(3, 2));

  EXPECT_EQ(assembled.world().players_size(), 2);
}

TEST(Parts, KeepsNamesAndLevelsBetweenTheTicksThatSendThem) {
  nanommo::protocol::World full = MakeWorld(3, 1);
  full.mutable_players(0)->set_level(4);
  full.mutable_players(0)->set_weapon(1);
  full.mutable_players(0)->set_guild("Iron Wolves");
  full.mutable_players(0)->set_faction(2);
  nanommo::protocol::World compact = MakeWorld(3, 2, 50);
  for (nanommo::protocol::Player& player : *compact.mutable_players()) {
    player.clear_name();
  }
  nanommo::Parts assembled;
  assembled.Add(full);
  assembled.Add(compact);

  const nanommo::protocol::World result = assembled.world();
  ASSERT_EQ(result.players_size(), 3);
  EXPECT_EQ(result.players(0).name(), "bot1");
  EXPECT_EQ(result.players(0).level(), 4u);
  EXPECT_EQ(result.players(0).weapon(), 1u);
  EXPECT_EQ(result.players(0).guild(), "Iron Wolves");
  EXPECT_EQ(result.players(0).faction(), 2u);
  EXPECT_EQ(result.players(0).x_cm(), 150);

  assembled.Add(MakeWorld(3, 3));
  EXPECT_EQ(assembled.world().players(0).weapon(), 0u);
  EXPECT_EQ(assembled.world().players(0).guild(), "");
}

TEST(Parts, TakesTheInputAckedFromTheNewestWorld) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(1, 1);
  first.set_acked(7);
  assembled.Add(first);
  nanommo::protocol::World second = MakeWorld(1, 2);
  second.set_acked(8);
  assembled.Add(second);
  EXPECT_EQ(assembled.world().acked(), 8u);
}

TEST(Parts, KeepsWhetherYoureAGameMasterAsTheNewestWorldHasIt) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(1, 1);
  first.mutable_game_master()->set_invisible(true);
  assembled.Add(first);
  EXPECT_TRUE(assembled.world().game_master().invisible());

  nanommo::protocol::World second = MakeWorld(1, 2);
  second.mutable_game_master();
  assembled.Add(second);
  EXPECT_TRUE(assembled.world().has_game_master());
  EXPECT_FALSE(assembled.world().game_master().invisible());

  assembled.Add(MakeWorld(1, 3));
  EXPECT_FALSE(assembled.world().has_game_master());
}

TEST(Parts, KeepsYourCooldownsAndSkills) {
  nanommo::protocol::World world = MakeWorld(1, 1);
  (*world.mutable_cooldowns())[2] = 1500;
  world.add_skills(1);
  world.add_skills(2);
  nanommo::Parts assembled;
  assembled.Add(world);

  const nanommo::protocol::World result = assembled.world();
  ASSERT_TRUE(result.cooldowns().contains(2));
  EXPECT_EQ(result.cooldowns().at(2), 1500u);
  EXPECT_EQ(
      std::vector<uint32_t>(result.skills().begin(), result.skills().end()),
      (std::vector<uint32_t>{1, 2}));
}

TEST(Parts, TakesYourWaitToComeBackFromTheNewestWorld) {
  nanommo::protocol::World dead = MakeWorld(1, 1);
  dead.set_respawn(7000);
  nanommo::Parts assembled;
  assembled.Add(dead);
  EXPECT_EQ(assembled.world().respawn(), 7000u);

  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().respawn(), 0u);
}

TEST(Parts, TakesHowTiredYourMountIsFromTheNewestWorld) {
  nanommo::protocol::World tired = MakeWorld(1, 1);
  tired.set_tired(0.5f);
  nanommo::Parts assembled;
  assembled.Add(tired);
  EXPECT_EQ(assembled.world().tired(), 0.5f);

  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().tired(), 0.0f);
}

TEST(Parts, TakesTheSeatYouSitOnFromTheNewestWorld) {
  nanommo::protocol::World seated = MakeWorld(1, 1);
  seated.set_seat(3);
  nanommo::Parts assembled;
  assembled.Add(seated);
  EXPECT_EQ(assembled.world().seat(), 3u);

  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().seat(), 0u);
}

TEST(Parts, TakesWhatYoureMakingFromTheNewestWorld) {
  nanommo::protocol::World making = MakeWorld(1, 1);
  making.mutable_crafting()->set_recipe(2);
  making.mutable_crafting()->set_done(4000);
  nanommo::Parts assembled;
  assembled.Add(making);
  EXPECT_EQ(assembled.world().crafting().recipe(), 2u);
  EXPECT_EQ(assembled.world().crafting().done(), 4000u);

  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().crafting().recipe(), 0u);
}

TEST(Parts, TakesCampusMartiussTimeLeftFromTheNewestWorld) {
  nanommo::protocol::World open = MakeWorld(1, 1);
  open.mutable_battle()->set_left(600);
  nanommo::Parts assembled;
  assembled.Add(open);
  EXPECT_EQ(assembled.world().battle().left(), 600u);

  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().battle().left(), 0u);
}

TEST(Parts, TakesTheTimeLeftInADungeonFromTheNewestWorld) {
  nanommo::protocol::World inside = MakeWorld(1, 1);
  inside.mutable_dungeon()->set_left(1200);
  nanommo::Parts assembled;
  assembled.Add(inside);
  EXPECT_EQ(assembled.world().dungeon().left(), 1200u);

  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().dungeon().left(), 0u);
}

TEST(Parts, TakesTheSkyFromTheNewestWorld) {
  nanommo::protocol::World first = MakeWorld(1, 1);
  first.mutable_sky()->set_day(0.5f);
  first.mutable_sky()->set_weather(nanommo::protocol::WEATHER_RAIN);
  first.mutable_sky()->set_strength(0.8f);
  nanommo::Parts assembled;
  assembled.Add(first);
  EXPECT_FLOAT_EQ(assembled.world().sky().day(), 0.5f);
  EXPECT_EQ(assembled.world().sky().weather(), nanommo::protocol::WEATHER_RAIN);

  nanommo::protocol::World second = MakeWorld(1, 2);
  second.mutable_sky()->set_day(0.51f);
  assembled.Add(second);
  EXPECT_FLOAT_EQ(assembled.world().sky().day(), 0.51f);
  EXPECT_EQ(assembled.world().sky().weather(),
            nanommo::protocol::WEATHER_CLEAR);
}

TEST(Parts, KeepsNpcsBetweenTheWorldsThatSendThemUntilTheyAreGone) {
  constexpr int64_t kSecond = 1'000'000;
  nanommo::protocol::World full = MakeWorld(1, kSecond);
  full.add_npcs()->set_id(1);
  full.mutable_npcs(0)->set_kind(1);
  nanommo::Parts assembled;
  assembled.Add(full);

  assembled.Add(MakeWorld(1, 3 * kSecond));
  ASSERT_EQ(assembled.world().npcs_size(), 1);
  EXPECT_EQ(assembled.world().npcs(0).kind(), 1u);

  assembled.Add(MakeWorld(1, 5 * kSecond));
  EXPECT_EQ(assembled.world().npcs_size(), 0);
}

TEST(Parts, KeepsNpcsAndCorruptedGroundOnAWalkToTheNextLand) {
  constexpr int64_t kSecond = 1'000'000;
  const auto walk = [](bool joined) {
    nanommo::protocol::World full = MakeWorld(1, kSecond);
    full.set_joined(joined);
    full.add_npcs()->set_id(1);
    full.add_blights()->set_id(1);
    nanommo::Parts assembled;
    assembled.Add(full);
    nanommo::protocol::World next = MakeWorld(1, kSecond + 50'000);
    next.set_land(full.land() + 1);
    next.set_joined(joined);
    assembled.Add(next);
    EXPECT_EQ(assembled.world().joined(), joined);
    return assembled.world().npcs_size() + assembled.world().blights_size();
  };
  EXPECT_EQ(walk(true), 2);
  EXPECT_EQ(walk(false), 0);
}

TEST(Parts, KeepsEachNpcByItsIdWhereItStands) {
  nanommo::protocol::World full = MakeWorld(1, 1'000'000);
  full.mutable_origin()->set_x_cm(3'200);
  for (const uint32_t id : {4u, 9u}) {
    nanommo::protocol::Npc* npc = full.add_npcs();
    npc->set_id(id);
    npc->set_kind(id);
    npc->set_x_cm(static_cast<int32_t>(id));
  }
  nanommo::Parts assembled;
  assembled.Add(full);

  const nanommo::protocol::World world = assembled.world();
  ASSERT_EQ(world.npcs_size(), 2);
  for (const nanommo::protocol::Npc& npc : world.npcs()) {
    EXPECT_EQ(npc.kind(), npc.id());
    EXPECT_EQ(npc.x_cm(), 3'200 + static_cast<int32_t>(npc.id()));
    EXPECT_FLOAT_EQ(npc.drawn_x(), 32.0f + npc.id() / 100.0f);
  }
}

TEST(Parts, KeepsTheCorruptedGroundUntilAFullWorldReplacesIt) {
  constexpr int64_t kSecond = 1'000'000;
  nanommo::protocol::World full = MakeWorld(1, kSecond);
  full.add_blights()->set_id(1);
  full.add_blights()->set_id(2);
  nanommo::Parts assembled;
  assembled.Add(full);
  assembled.Add(MakeWorld(1, kSecond + 50'000));
  EXPECT_EQ(assembled.world().blights_size(), 2);

  full = MakeWorld(1, 2 * kSecond);
  full.add_blights()->set_id(2);
  full.mutable_blights(0)->set_grown(40);
  assembled.Add(full);
  ASSERT_EQ(assembled.blights().size(), 1u);
  EXPECT_EQ(assembled.blights()[0].id(), 2u);
  EXPECT_EQ(assembled.blights()[0].grown(), 40u);

  assembled.Add(MakeWorld(1, 6 * kSecond));
  EXPECT_EQ(assembled.world().blights_size(), 0);
}

TEST(Parts, KeepsTheStillAsTheyWereAndSaysWhichWorldCameWhole) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(3, 1);
  assembled.Add(first);
  EXPECT_EQ(assembled.whole(), 1);

  nanommo::protocol::World next = MakeWorld(1, 2, 500);
  next.add_still_players(next.players(0).id() + 1);
  next.add_still_players(next.players(0).id() + 2);
  assembled.Add(next);
  const nanommo::protocol::World result = assembled.world();
  ASSERT_EQ(result.players_size(), 3);
  EXPECT_EQ(result.players(1).x_cm(), first.players(1).x_cm());
  EXPECT_EQ(assembled.whole(), 2);
}

TEST(Parts, KeepsThoseTheServerHeldBackAsTheyWere) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(3, 1);
  nanommo::protocol::Monster* monster = first.add_monsters();
  monster->set_id(7);
  monster->set_x_cm(400);
  assembled.Add(first);

  nanommo::protocol::World next = MakeWorld(1, 2, 500);
  next.add_held_players(next.players(0).id() + 1);
  next.add_held_players(next.players(0).id() + 2);
  next.add_held_monsters(7);
  assembled.Add(next);
  const nanommo::protocol::World result = assembled.world();
  ASSERT_EQ(result.players_size(), 3);
  EXPECT_EQ(result.players(1).x_cm(), first.players(1).x_cm());
  EXPECT_EQ(result.players(2).x_cm(), first.players(2).x_cm());
  ASSERT_EQ(result.monsters_size(), 1);
  EXPECT_EQ(result.monsters(0).x_cm(), 400);
  EXPECT_EQ(assembled.whole(), 2);
  EXPECT_EQ(result.held_players_size(), 2);
  EXPECT_EQ(result.held_monsters_size(), 1);

  assembled.Add(MakeWorld(1, 3, 600));
  EXPECT_EQ(assembled.world().players_size(), 1);
  EXPECT_EQ(assembled.world().monsters_size(), 0);
  EXPECT_EQ(assembled.world().held_players_size(), 0);
}

TEST(Parts, SaysThatThoseOfALostPartAreAsTheyLastCame) {
  nanommo::Parts assembled;
  assembled.Add(MakeWorld(3, 1));
  nanommo::protocol::World next = MakeWorld(1, 2, 500);
  next.set_parts(2);
  assembled.Add(next);
  EXPECT_EQ(assembled.world().players_size(), 3);
  EXPECT_EQ(assembled.world().held_players_size(), 2);
}

nanommo::protocol::World Moved(int64_t sent,
                               const std::vector<std::vector<uint32_t>>& lists,
                               int32_t x_cm, int32_t z_cm = 0, int32_t gait = 0,
                               nanommo::Origin origin = {}) {
  std::string bytes;
  for (const std::vector<uint32_t>& ids : lists) {
    std::vector<nanommo::MovedUnit> units;
    units.reserve(ids.size());
    for (const uint32_t id : ids) {
      units.push_back({.id = id, .x_cm = x_cm, .z_cm = z_cm, .gait = gait});
    }
    bytes += nanommo::PackMoved(
        nanommo::protocol::World::kMovedPlayersFieldNumber, units, origin);
  }
  nanommo::protocol::World world = Parse(bytes);
  world.set_sent(sent);
  world.mutable_origin()->set_x_cm(origin.x_cm);
  world.mutable_origin()->set_z_cm(origin.z_cm);
  return world;
}

TEST(Parts, PacksAYawAndWhetherItWalks) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(1, 1);
  first.mutable_players(0)->set_motion(nanommo::protocol::MOTION_WALK);
  assembled.Add(first);
  int64_t sent = 1;
  for (const auto& [yaw, motion, shown] :
       {std::tuple{0.0f, nanommo::protocol::MOTION_RUN,
                   nanommo::protocol::MOTION_RUN},
        {3.1f, nanommo::protocol::MOTION_WALK, nanommo::protocol::MOTION_WALK},
        {-3.1f, nanommo::protocol::MOTION_ATTACK,
         nanommo::protocol::MOTION_IDLE},
        {-0.7f, nanommo::protocol::MOTION_IDLE,
         nanommo::protocol::MOTION_IDLE}}) {
    assembled.Add(Moved(++sent, {{first.players(0).id()}}, 100, -200,
                        nanommo::PackGait(yaw, motion)));
    const nanommo::protocol::Player player = assembled.world().players(0);
    EXPECT_EQ(player.x_cm(), 100);
    EXPECT_EQ(player.z_cm(), -200);
    EXPECT_FLOAT_EQ(player.drawn_z(), -2.0f);
    EXPECT_NEAR(player.yaw(), yaw, 0.013f);
    EXPECT_EQ(player.motion(), shown);
  }
}

TEST(Parts, KeepsAWalkBackwardsThroughPackedMoves) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(1, 1);
  first.mutable_players(0)->set_motion(nanommo::protocol::MOTION_BACK);
  assembled.Add(first);
  int64_t sent = 1;
  for (const nanommo::protocol::Motion motion :
       {nanommo::protocol::MOTION_BACK, nanommo::protocol::MOTION_BACK,
        nanommo::protocol::MOTION_WALK}) {
    assembled.Add(Moved(++sent, {{first.players(0).id()}}, 100, -200,
                        nanommo::PackGait(1.5f, motion)));
    EXPECT_EQ(assembled.world().players(0).motion(), motion);
    EXPECT_NEAR(assembled.world().players(0).yaw(), 1.5f, 0.013f);
  }
}

TEST(Parts, MovesThoseOfSeveralListsWithTheRestAsItWas) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(9, 1);
  for (nanommo::protocol::Player& player : *first.mutable_players()) {
    player.set_health(70);
  }
  assembled.Add(first);
  assembled.Add(Moved(2, {{1, 4, 5}, {2, 9}}, 40'000, -30'000, 0,
                      {.x_cm = 39'000, .z_cm = -29'000}));

  const nanommo::protocol::World world = assembled.world();
  ASSERT_EQ(world.players_size(), 5);
  for (const nanommo::protocol::Player& player : world.players()) {
    EXPECT_EQ(player.x_cm(), 40'000) << player.id();
    EXPECT_EQ(player.z_cm(), -30'000) << player.id();
    EXPECT_EQ(player.health(), 70u);
    EXPECT_EQ(player.name(), "bot" + std::to_string(player.id()));
  }
}

TEST(Parts, LeavesOutOneMovedThatItHasntHadWhole) {
  nanommo::Parts assembled;
  assembled.Add(MakeWorld(1, 1));
  assembled.Add(Moved(2, {{1, 2}}, 500));
  EXPECT_EQ(assembled.world().players_size(), 1);
}

TEST(Parts, KeepsThoseThatAWorldOfChangesLeavesOutUntilTheyreGone) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(3, 1);
  first.add_monsters()->set_id(2);
  assembled.Add(first);

  nanommo::protocol::World next = Moved(2, {{1}}, 900);
  next.set_changes(true);
  assembled.Add(next);
  nanommo::protocol::World world = assembled.world();
  ASSERT_EQ(world.players_size(), 3);
  EXPECT_EQ(world.players(0).x_cm(), 900);
  EXPECT_EQ(world.players(1).x_cm(), first.players(1).x_cm());
  EXPECT_EQ(world.monsters_size(), 1);
  EXPECT_EQ(world.held_players_size(), 0);

  next.set_sent(3);
  next.add_gone_players(2);
  assembled.Add(next);
  EXPECT_EQ(assembled.world().players_size(), 2);
  EXPECT_EQ(assembled.world().monsters_size(), 1);
  next.set_sent(4);
  next.add_gone_monsters(2);
  assembled.Add(next);
  EXPECT_EQ(assembled.world().monsters_size(), 0);

  assembled.Add(MakeWorld(1, 5));
  EXPECT_EQ(assembled.world().players_size(), 1);
}

TEST(Parts, TellsWhichOfTheLastWorldsCameWhole) {
  nanommo::Parts assembled;
  nanommo::protocol::Input input;
  assembled.TellSeen(input);
  EXPECT_EQ(input.seen(), 0);
  for (const int64_t sent : {100, 150, 200, 250, 300, 350}) {
    nanommo::protocol::World world = MakeWorld(1, sent);
    world.set_parts(sent == 250 ? 2 : 1);
    assembled.Add(world);
  }
  assembled.TellSeen(input);
  EXPECT_EQ(input.seen(), 350);
  EXPECT_EQ(std::vector<uint32_t>(input.seen_before().begin(),
                                  input.seen_before().end()),
            (std::vector<uint32_t>{50, 150, 200}));
}

TEST(Parts, PacksNumbersAsProtobufWould) {
  nanommo::protocol::World world;
  for (const std::vector<uint32_t>& ids :
       {std::vector<uint32_t>{7},
        std::vector<uint32_t>{1, 127, 128, 4'000'000'000},
        std::vector<uint32_t>(128, 300)}) {
    world.Clear();
    world.mutable_still_players()->Add(ids.begin(), ids.end());
    EXPECT_EQ(nanommo::PackIds(
                  nanommo::protocol::World::kStillPlayersFieldNumber, ids),
              world.SerializeAsString());
  }

  world.Clear();
  for (const int32_t number :
       {-7, -1, 63, -64, 64, -65, 2'000'000'000, -2'000'000'000}) {
    world.add_moved_players(number);
  }
  const std::vector<nanommo::MovedUnit> units = {
      {.id = 7, .x_cm = 9, .z_cm = 83, .gait = -64},
      {.id = 71, .x_cm = -55, .z_cm = 2'000'000'020, .gait = -2'000'000'000}};
  EXPECT_EQ(
      nanommo::PackMoved(nanommo::protocol::World::kMovedPlayersFieldNumber,
                         units, {.x_cm = 10, .z_cm = 20}),
      world.SerializeAsString());
}

TEST(Parts, LeavesRoomInADatagramForAsMuchAsTheOwnPartTakes) {
  const std::string unplaced(100, 'x');
  const std::vector<nanommo::Piece> pieces(
      40, {.kind = nanommo::Piece::Kind::kPlayer, .bytes = unplaced});
  for (const std::size_t own : {0u, 60u, 400u}) {
    const std::vector<std::string> parts =
        nanommo::Split(pieces, {}, 1'800'000'000'000'000, own);
    std::size_t most = 0;
    for (const std::string& part : parts) {
      most = std::max(most, part.size() + own);
    }
    EXPECT_LE(most, nanommo::kMaxDatagramSize);
    EXPECT_GT(most, nanommo::kMaxDatagramSize - 130);
  }
}

TEST(Parts, KeepsTheStoreyOfThoseItGetsWholeAndMoved) {
  for (const int storey : {-1, 0, 3, 14}) {
    nanommo::Parts parts;
    nanommo::protocol::World world;
    world.set_sent(1);
    nanommo::protocol::Player* player = world.add_players();
    player->set_id(1);
    nanommo::Put(*player, {.x = 1.0f, .z = 2.0f, .storey = storey});
    const std::string unplaced = nanommo::Unplaced(*player);
    std::string bytes;
    nanommo::AppendTo(bytes, nanommo::Placed(*player, unplaced), {});
    nanommo::protocol::World whole;
    ASSERT_TRUE(whole.ParseFromString(bytes));
    whole.set_sent(1);
    parts.Add(whole);
    EXPECT_EQ(parts.world().players(0).storey(), storey);

    parts.Add(Moved(
        2, {{1}}, 120, 200,
        nanommo::PackGait(-1.0f, nanommo::protocol::MOTION_WALK, storey + 1)));
    EXPECT_EQ(parts.world().players(0).storey(), storey + 1);
    EXPECT_EQ(parts.world().players(0).motion(),
              nanommo::protocol::MOTION_WALK);
    EXPECT_NEAR(parts.world().players(0).yaw(), -1.0f, 0.03f);
  }
}

TEST(Parts, MovesADiverToTheHeightInItsGait) {
  const auto metres = [](const nanommo::protocol::Player& player) {
    return nanommo::PositionOf(player).height.metres();
  };
  for (const int32_t height : {-1, -31, -120, -970, 640}) {
    nanommo::Parts parts;
    nanommo::protocol::World world;
    world.set_sent(1);
    nanommo::protocol::Player* player = world.add_players();
    player->set_id(1);
    nanommo::Put(*player, {.x = 1.0f, .z = 2.0f, .height = -0.5f});
    const std::string unplaced = nanommo::Unplaced(*player);
    std::string bytes;
    nanommo::AppendTo(bytes, nanommo::Placed(*player, unplaced), {});
    nanommo::protocol::World whole;
    ASSERT_TRUE(whole.ParseFromString(bytes));
    whole.set_sent(1);
    parts.Add(whole);
    EXPECT_FLOAT_EQ(metres(parts.world().players(0)), -0.5f);

    parts.Add(Moved(
        2, {{1}}, 120, 200,
        nanommo::PackGait(-1.0f, nanommo::protocol::MOTION_RUN, 0, height)));
    const nanommo::protocol::Player moved = parts.world().players(0);
    EXPECT_FLOAT_EQ(metres(moved), static_cast<float>(height) / 100.0f);
    EXPECT_EQ(moved.storey(), 0);
    EXPECT_EQ(moved.motion(), nanommo::protocol::MOTION_RUN);
    EXPECT_NEAR(moved.yaw(), -1.0f, 0.03f);

    parts.Add(Moved(3, {{1}}, 120, 200,
                    nanommo::PackGait(0.0f, nanommo::protocol::MOTION_IDLE)));
    EXPECT_EQ(metres(parts.world().players(0)), 0.0f);
  }
}

TEST(Parts, MovesAPlayerInTheAirOverAStorey) {
  for (const int32_t storey : {-1, 0, 2, 7}) {
    for (const int32_t height : {1, 115, 2'400}) {
      nanommo::Parts parts;
      nanommo::protocol::World world;
      world.set_sent(1);
      nanommo::protocol::Player* player = world.add_players();
      player->set_id(1);
      nanommo::Put(*player, {.x = 1.0f, .z = 2.0f, .storey = storey});
      parts.Add(world);
      parts.Add(Moved(2, {{1}}, 120, 200,
                      nanommo::PackGait(1.0f, nanommo::protocol::MOTION_RUN,
                                        storey, height)));
      const nanommo::Position at =
          nanommo::PositionOf(parts.world().players(0));
      EXPECT_EQ(at.storey, storey);
      EXPECT_FLOAT_EQ(at.height.metres(), static_cast<float>(height) / 100.0f);
      EXPECT_EQ(parts.world().players(0).motion(),
                nanommo::protocol::MOTION_RUN);
    }
  }
}

TEST(Parts, AHeightCostsNothingOnFootAndAtMostTwoBytesInAMove) {
  const auto moved = [](int32_t height) {
    const std::vector<nanommo::MovedUnit> units = {
        {.id = 7,
         .x_cm = 120,
         .z_cm = 200,
         .gait = nanommo::PackGait(1.0f, nanommo::protocol::MOTION_RUN, 0,
                                   height)}};
    return nanommo::PackMoved(1, units, {}).size();
  };
  EXPECT_EQ(moved(-470), moved(0) + 1);
  EXPECT_LE(moved(-10'000), moved(0) + 2);

  nanommo::protocol::Player player;
  nanommo::Put(player, {.x = 1.0f, .z = 2.0f});
  const std::size_t on_foot = nanommo::Unplaced(player).size();
  nanommo::protocol::Player before;
  before.set_x_cm(100);
  before.set_z_cm(200);
  EXPECT_EQ(on_foot, nanommo::Unplaced(before).size());
}

TEST(Parts, HasItsMonstersWithoutCopyingTheWorld) {
  nanommo::Parts assembled;
  nanommo::protocol::World world = MakeWorld(2, 1);
  for (uint32_t id : {7u, 3u}) {
    nanommo::protocol::Monster* monster = world.add_monsters();
    monster->set_id(id);
    monster->set_x_cm(static_cast<int32_t>(id) * 100);
    monster->set_motion(nanommo::protocol::MOTION_SKILL);
  }
  assembled.Add(world);

  const auto& monsters = assembled.monsters();
  const nanommo::protocol::World whole = assembled.world();
  ASSERT_EQ(monsters.size(), 2u);
  ASSERT_EQ(whole.monsters_size(), 2);
  for (const nanommo::protocol::Monster& monster : whole.monsters()) {
    ASSERT_TRUE(monsters.contains(monster.id()));
    EXPECT_EQ(monsters.at(monster.id()).x_cm(), monster.x_cm());
    EXPECT_EQ(monsters.at(monster.id()).motion(), monster.motion());
  }
}

TEST(Parts, PutsAPiecesPlaceFromTheOriginAsProtobufWould) {
  nanommo::protocol::Monster monster;
  monster.set_id(9);
  monster.set_kind(4);
  monster.set_x_cm(1'234'567);
  monster.set_z_cm(-89);
  monster.set_health(30);
  const std::string unplaced = nanommo::Unplaced(monster);
  const nanommo::Piece piece = nanommo::Placed(monster, unplaced);
  const nanommo::Origin origin{.x_cm = 1'230'000, .z_cm = -89};

  std::string bytes;
  nanommo::AppendTo(bytes, piece, origin);

  nanommo::protocol::World expected;
  nanommo::protocol::Monster* from_origin = expected.add_monsters();
  *from_origin = monster;
  from_origin->set_x_cm(4'567);
  from_origin->set_z_cm(0);
  nanommo::protocol::World sent;
  ASSERT_TRUE(sent.ParseFromString(bytes));
  EXPECT_EQ(sent.SerializeAsString(), expected.SerializeAsString());
  EXPECT_EQ(bytes.size(), nanommo::SizeOf(piece, origin));
}

TEST(Parts, TakesTwoBytesEachWayForAUnitWithin80MetresOfTheOrigin) {
  nanommo::protocol::Player player;
  player.set_id(1);
  const nanommo::Origin origin{.x_cm = 3'201'600, .z_cm = -1'600};
  player.set_x_cm(origin.x_cm + 7'999);
  player.set_z_cm(origin.z_cm - 8'000);
  const std::string unplaced = nanommo::Unplaced(player);
  const nanommo::Piece piece = nanommo::Placed(player, unplaced);

  EXPECT_EQ(nanommo::SizeOf(piece, origin), 2 + unplaced.size() + 3 + 3);
  EXPECT_EQ(nanommo::SizeOf(piece, {}), 2 + unplaced.size() + 5 + 4);
}

TEST(Parts, KeepsUnitsFromTheLandsMiddleWhicheverOriginTheyCameFrom) {
  nanommo::protocol::World first = MakeWorld(2, 1, 5'000'000);
  nanommo::Parts assembled;
  for (const std::string& part :
       Split(first, {.x_cm = 5'001'600, .z_cm = 1'600})) {
    nanommo::protocol::World parsed;
    ASSERT_TRUE(parsed.ParseFromString(part));
    assembled.Add(parsed);
  }
  nanommo::protocol::World result = assembled.world();
  ASSERT_EQ(result.players_size(), 2);
  EXPECT_EQ(result.players(1).x_cm(), 5'000'200);
  EXPECT_EQ(result.players(1).z_cm(), 200);
  EXPECT_FALSE(result.has_origin());
  EXPECT_FLOAT_EQ(result.players(1).drawn_x(), 50'002.0f);
  EXPECT_FLOAT_EQ(result.players(1).drawn_z(), 2.0f);

  for (const std::string& part :
       Split(MakeWorld(1, 2, 5'000'050), {.x_cm = 4'998'400, .z_cm = -1'600})) {
    nanommo::protocol::World parsed;
    ASSERT_TRUE(parsed.ParseFromString(part));
    parsed.add_still_players(2);
    assembled.Add(parsed);
  }
  result = assembled.world();
  ASSERT_EQ(result.players_size(), 2);
  EXPECT_EQ(result.players(0).x_cm(), 5'000'150);
  EXPECT_EQ(result.players(0).z_cm(), 100);
  EXPECT_EQ(result.players(1).x_cm(), 5'000'200);
}

TEST(Parts, FindsAUnitOfAWorldAsItCameFromItsOrigin) {
  nanommo::protocol::World world;
  world.mutable_origin()->set_x_cm(-3'201'600);
  world.mutable_origin()->set_z_cm(1'600);
  nanommo::protocol::Player* player = world.add_players();
  player->set_x_cm(-25);
  player->set_z_cm(7'999);

  const nanommo::Position at = nanommo::PositionIn(world, *player);
  EXPECT_EQ(at.x.millimetres(), -32'016'250);
  EXPECT_EQ(at.z.millimetres(), 95'990);
}
