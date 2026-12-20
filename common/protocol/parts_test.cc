#include "common/protocol/parts.h"

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "gtest/gtest.h"

#include "common/protocol/positions.h"

namespace {

// Players 1 m apart, east of the land's middle, from 1 m, and as far again
// south, moved east by `shift_cm`.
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

// The world's players and monsters, each in a piece, from the land's middle,
// split into parts from the origin, which each part has, as a server's own
// part gives it. The strings the pieces read stay put in a deque.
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
  std::vector<std::string> parts = nanommo::Split(pieces, origin, world.sent());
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
  you.set_respawn(4'000'000'000);
  you.mutable_crafting()->set_recipe(4'000'000'000);
  you.mutable_crafting()->set_done(4'000'000'000);
  you.mutable_battle()->set_left(4'000'000'000);
  for (uint32_t faction = 1; faction <= 3; ++faction) {
    (*you.mutable_battle()->mutable_kills())[faction] = 4'000'000'000;
  }
  // And the four standards, each held by a faction, whose ids are small, and
  // each faction's score and its three towers standing.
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
  // And an origin as far out as a place goes.
  you.mutable_origin()->set_x_cm(-2'000'000'000);
  you.mutable_origin()->set_z_cm(-2'000'000'000);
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

  // A world with their name, and no weapon or guild: they've put it away, and
  // left the guild.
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

  // Shown again, the newest has a game master who isn't hidden, which
  // protobuf sends as an empty part.
  nanommo::protocol::World second = MakeWorld(1, 2);
  second.mutable_game_master();
  assembled.Add(second);
  EXPECT_TRUE(assembled.world().has_game_master());
  EXPECT_FALSE(assembled.world().game_master().invisible());

  // And a world without it isn't a game master's.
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

  // Back, with no wait in the world, as protobuf leaves out a zero.
  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().respawn(), 0u);
}

TEST(Parts, TakesWhatYoureMakingFromTheNewestWorld) {
  nanommo::protocol::World making = MakeWorld(1, 1);
  making.mutable_crafting()->set_recipe(2);
  making.mutable_crafting()->set_done(4000);
  nanommo::Parts assembled;
  assembled.Add(making);
  EXPECT_EQ(assembled.world().crafting().recipe(), 2u);
  EXPECT_EQ(assembled.world().crafting().done(), 4000u);

  // Made, or stopped, it's nothing.
  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().crafting().recipe(), 0u);
}

TEST(Parts, TakesCampusMartiussTimeLeftFromTheNewestWorld) {
  nanommo::protocol::World open = MakeWorld(1, 1);
  open.mutable_battle()->set_left(600);
  nanommo::Parts assembled;
  assembled.Add(open);
  EXPECT_EQ(assembled.world().battle().left(), 600u);

  // Closed, it's none.
  assembled.Add(MakeWorld(1, 2));
  EXPECT_EQ(assembled.world().battle().left(), 0u);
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

  // The next full world, a second later, was lost.
  assembled.Add(MakeWorld(1, 3 * kSecond));
  ASSERT_EQ(assembled.world().npcs_size(), 1);
  EXPECT_EQ(assembled.world().npcs(0).kind(), 1u);

  assembled.Add(MakeWorld(1, 5 * kSecond));
  EXPECT_EQ(assembled.world().npcs_size(), 0);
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

TEST(Parts, KeepsWhatsOnTheGroundUntilAFullWorldReplacesIt) {
  constexpr int64_t kSecond = 1'000'000;
  nanommo::protocol::World full = MakeWorld(1, kSecond);
  full.add_ground()->set_id(1);
  full.add_ground()->set_id(2);
  nanommo::Parts assembled;
  assembled.Add(full);
  assembled.Add(MakeWorld(1, kSecond + 50'000));
  EXPECT_EQ(assembled.world().ground_size(), 2);

  full = MakeWorld(1, 2 * kSecond);
  full.add_ground()->set_id(2);
  assembled.Add(full);
  ASSERT_EQ(assembled.world().ground_size(), 1);
  EXPECT_EQ(assembled.world().ground(0).id(), 2u);

  assembled.Add(MakeWorld(1, 6 * kSecond));
  EXPECT_EQ(assembled.world().ground_size(), 0);
}

TEST(Parts, KeepsTheStillAsTheyWereAndSaysWhichWorldCameWhole) {
  nanommo::Parts assembled;
  nanommo::protocol::World first = MakeWorld(3, 1);
  assembled.Add(first);
  EXPECT_EQ(assembled.whole(), 1);

  // A whole world with player 1 in it and the others still: none of them go.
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

  // A whole world with player 1 in it, and the others and the monster held
  // back: none of them go, and each is where it was.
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
  // And it says which, as where it has them isn't where they are.
  EXPECT_EQ(result.held_players_size(), 2);
  EXPECT_EQ(result.held_monsters_size(), 1);

  // In the next, nobody's held or still but player 1: the rest have gone.
  assembled.Add(MakeWorld(1, 3, 600));
  EXPECT_EQ(assembled.world().players_size(), 1);
  EXPECT_EQ(assembled.world().monsters_size(), 0);
  EXPECT_EQ(assembled.world().held_players_size(), 0);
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

  // The same monsters as its world has, by their ids.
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

  // As if the server had the monster from the origin, which leaves out z_cm
  // at zero, as protobuf leaves a zero out.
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

  // The list's tag and length, and a tag and two bytes for each coordinate.
  EXPECT_EQ(nanommo::SizeOf(piece, origin), 2 + unplaced.size() + 3 + 3);
  // From the land's middle, 32 km out, x takes four bytes, and z three.
  EXPECT_EQ(nanommo::SizeOf(piece, {}), 2 + unplaced.size() + 5 + 4);
}

TEST(Parts, KeepsUnitsFromTheLandsMiddleWhicheverOriginTheyCameFrom) {
  // A player far out in the land, as each part gives it, from the middle of
  // the cell the client's player was in, which moves as they do.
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
  // Where it's drawn is where it is, in metres.
  EXPECT_FLOAT_EQ(result.players(1).drawn_x(), 50'002.0f);
  EXPECT_FLOAT_EQ(result.players(1).drawn_z(), 2.0f);

  // The next comes from another origin, with player 2 still, which stays
  // where it was, and player 1 moved.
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
