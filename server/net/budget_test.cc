#include "server/net/budget.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/container/flat_hash_map.h"
#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "server/net/interest.h"
#include "server/net/remembered.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

// A player at x and z, whose health changes its piece, and whose name goes
// with it once a second.
Serialized PlayerAt(uint32_t id, float x, float z, uint32_t health) {
  protocol::Player player;
  player.set_id(id);
  player.set_health(health);
  std::string piece = Unplaced(player);
  player.set_name(absl::StrCat("player ", id));
  return {Piece::Kind::kPlayer,
          {.x = x, .z = z},
          std::move(piece),
          Unplaced(player)};
}

// And a monster, whose kind goes with it once a second.
Serialized MonsterAt(uint32_t id, float x, float z, uint32_t health) {
  protocol::Monster monster;
  monster.set_id(id);
  monster.set_health(health);
  std::string piece = Unplaced(monster);
  monster.set_kind(1);
  return {Piece::Kind::kMonster,
          {.x = x, .z = z},
          std::move(piece),
          Unplaced(monster)};
}

// A datagram has room for 850 bytes of pieces, past the room its header and
// the client's own part take (kRoom, in common/protocol/parts.cc).
constexpr std::size_t kRoomForPieces = kMaxDatagramSize - 350;

// What a world's pieces carried.
struct Went {
  std::set<uint32_t> players;
  std::set<uint32_t> monsters;
  std::set<uint32_t> named;
  std::set<uint32_t> still_players;
  std::set<uint32_t> still_monsters;
  std::set<uint32_t> held_players;
  std::set<uint32_t> held_monsters;
  // The bytes of the players and monsters that went whole.
  std::size_t bytes = 0;
  // The pieces of ids, and whether they all came before the rest.
  std::vector<std::size_t> ids;
  bool ids_first = true;
};

Went Read(const std::vector<Piece>& pieces, Origin origin = {}) {
  Went went;
  for (const Piece& each : pieces) {
    std::string bytes;
    AppendTo(bytes, each, origin);
    EXPECT_EQ(bytes.size(), SizeOf(each, origin));
    protocol::World piece;
    EXPECT_TRUE(piece.ParseFromString(bytes));
    const int ids = piece.still_players_size() + piece.still_monsters_size() +
                    piece.held_players_size() + piece.held_monsters_size();
    if (ids > 0) {
      went.ids_first =
          went.ids_first && went.players.empty() && went.monsters.empty();
      went.ids.push_back(static_cast<std::size_t>(ids));
      EXPECT_LE(bytes.size(), kRoomForPieces);
    } else {
      went.bytes += bytes.size();
    }
    for (const protocol::Player& player : piece.players()) {
      went.players.insert(player.id());
      if (!player.name().empty()) {
        went.named.insert(player.id());
      }
    }
    for (const protocol::Monster& monster : piece.monsters()) {
      went.monsters.insert(monster.id());
    }
    went.still_players.insert(piece.still_players().begin(),
                              piece.still_players().end());
    went.still_monsters.insert(piece.still_monsters().begin(),
                               piece.still_monsters().end());
    went.held_players.insert(piece.held_players().begin(),
                             piece.held_players().end());
    went.held_monsters.insert(piece.held_monsters().begin(),
                              piece.held_monsters().end());
  }
  return went;
}

// A client at the middle, player 1, and what's in view of it, one world at a
// time, 50 ms apart.
class Budget : public testing::Test {
 protected:
  Went Tick(std::size_t budget, bool full = false) {
    sent_ += 50'000;
    view_.players.clear();
    view_.monsters.clear();
    for (const auto& [id, unit] : players_) {
      view_.players.push_back(id);
    }
    for (const auto& [id, unit] : monsters_) {
      view_.monsters.push_back(id);
    }
    remembered_.Start(sent_, 1, seen_, full,
                      view_.players.size() + view_.monsters.size());
    const Went went = Read(Choose(remembered_, view_, 1, you_, players_,
                                  monsters_, {}, budget, ids_, tally_));
    // The client has each world whole, and says so for the next.
    seen_ = sent_;
    return went;
  }

  Remembered remembered_;
  View view_;
  Player you_;
  absl::flat_hash_map<uint32_t, Serialized> players_;
  absl::flat_hash_map<uint32_t, Serialized> monsters_;
  std::vector<std::string> ids_;
  Tally tally_;
  int64_t sent_ = 1'000'000;
  int64_t seen_ = 0;
};

TEST(Growth, IsRyzomsTenThousandOverTheDistanceInMillimetres) {
  EXPECT_FLOAT_EQ(Growth(1.0f), 10.0f);
  EXPECT_FLOAT_EQ(Growth(10.0f), 1.0f);
  EXPECT_FLOAT_EQ(Growth(100.0f), 0.1f);
  // From a tenth of a metre, it's a hundred.
  EXPECT_FLOAT_EQ(Growth(0.1f), 100.0f);
  EXPECT_FLOAT_EQ(Growth(0.0f), 100.0f);
}

TEST_F(Budget, WhatFitsGoesWholeAndWhatTheClientHasByItsId) {
  for (uint32_t id = 2; id <= 6; ++id) {
    players_.emplace(id, PlayerAt(id, static_cast<float>(id), 0.0f, 100));
  }
  Went went = Tick(10'000, true);
  EXPECT_EQ(went.players, (std::set<uint32_t>{2, 3, 4, 5, 6}));
  EXPECT_TRUE(went.held_players.empty());

  // 2 changes, and the client has the last world: the rest go by their ids.
  players_.insert_or_assign(2, PlayerAt(2, 2.0f, 0.0f, 99));
  went = Tick(10'000);
  EXPECT_EQ(went.players, std::set<uint32_t>{2});
  EXPECT_EQ(went.still_players, (std::set<uint32_t>{3, 4, 5, 6}));
  EXPECT_TRUE(went.held_players.empty());
  EXPECT_EQ(tally_.whole, 6u);
  EXPECT_EQ(tally_.still, 4u);
  EXPECT_EQ(tally_.held, 0u);
}

TEST_F(Budget, TheNearestGoFirstUntilTheBudgetsSpent) {
  // Ten players 2 to 20 metres off, which all go with their names first.
  for (uint32_t id = 2; id <= 11; ++id) {
    players_.emplace(id, PlayerAt(id, 2.0f * (id - 1), 0.0f, 100));
  }
  Tick(10'000, true);
  // Then each changes, and there's room for three.
  for (uint32_t id = 2; id <= 11; ++id) {
    players_.insert_or_assign(id, PlayerAt(id, 2.0f * (id - 1), 0.0f, 99));
  }
  // In the world, with its place.
  const std::size_t size = SizeOf(players_.at(2).Whole(false), {});
  const Went went = Tick(3 * size);
  EXPECT_EQ(went.players, (std::set<uint32_t>{2, 3, 4}));
  EXPECT_EQ(went.held_players, (std::set<uint32_t>{5, 6, 7, 8, 9, 10, 11}));
  EXPECT_EQ(went.bytes, 3 * size);
  EXPECT_EQ(tally_.held, 7u);
}

TEST_F(Budget, TheLastToGoCanGoOverTheBudget) {
  players_.emplace(2, PlayerAt(2, 5.0f, 0.0f, 100));
  players_.emplace(3, PlayerAt(3, 10.0f, 0.0f, 100));
  // A byte of room: the nearest goes, as no piece is too big to ever go.
  const Went went = Tick(1);
  EXPECT_EQ(went.players, std::set<uint32_t>{2});
  EXPECT_EQ(went.held_players, std::set<uint32_t>{3});
}

TEST_F(Budget, ThoseInThePlayersFightGoWhateverTheBudget) {
  you_.target = 3;
  you_.target_player = 2;
  // The player's own, and the player and the monster they've picked.
  players_.emplace(1, PlayerAt(1, 0.0f, 0.0f, 100));
  players_.emplace(2, PlayerAt(2, 30.0f, 0.0f, 100));
  monsters_.emplace(3, MonsterAt(3, 30.0f, 0.0f, 100));
  // A monster coming for them, and a player at war with them who's picked
  // them, and their twins, after someone else.
  monsters_.emplace(4, MonsterAt(4, 40.0f, 0.0f, 100));
  monsters_.at(4).after = 1;
  monsters_.emplace(5, MonsterAt(5, 40.0f, 0.0f, 100));
  monsters_.at(5).after = 9;
  players_.emplace(6, PlayerAt(6, 40.0f, 0.0f, 100));
  players_.at(6).after = 1;
  players_.emplace(7, PlayerAt(7, 40.0f, 0.0f, 100));
  players_.at(7).after = 9;
  // A monster whose skill's shape reaches them, and one whose doesn't.
  monsters_.emplace(8, MonsterAt(8, 4.0f, 0.0f, 100));
  monsters_.at(8).reach = 5.0f;
  monsters_.emplace(9, MonsterAt(9, 6.0f, 0.0f, 100));
  monsters_.at(9).reach = 5.0f;

  const Went went = Tick(0, true);
  EXPECT_EQ(went.players, (std::set<uint32_t>{1, 2, 6}));
  EXPECT_EQ(went.monsters, (std::set<uint32_t>{3, 4, 8}));
  EXPECT_EQ(went.held_players, std::set<uint32_t>{7});
  EXPECT_EQ(went.held_monsters, (std::set<uint32_t>{5, 9}));
}

TEST_F(Budget, EachGoesInItsTurnTheNearerTheMoreOften) {
  // Twenty players 2 to 40 metres off, each changed in every world, and
  // room for five a world.
  for (uint32_t id = 2; id <= 21; ++id) {
    players_.emplace(id, PlayerAt(id, 2.0f * (id - 1), 0.0f, 100));
  }
  Tick(10'000, true);
  // In the world, with its place.
  const std::size_t size = SizeOf(players_.at(2).Whole(false), {});
  std::map<uint32_t, int> sends;
  std::map<uint32_t, int> last;
  std::map<uint32_t, int> longest;
  for (int world = 1; world <= 200; ++world) {
    for (uint32_t id = 2; id <= 21; ++id) {
      players_.insert_or_assign(
          id, PlayerAt(id, 2.0f * (id - 1), 0.0f, 100 + world % 20));
    }
    const Went went = Tick(5 * size);
    ASSERT_EQ(went.players.size() + went.held_players.size(), 20u);
    for (const uint32_t id : went.players) {
      if (world > 100) {
        ++sends[id];
        longest[id] = std::max(longest[id], world - last[id]);
      }
      last[id] = world;
    }
  }
  // The nearest goes in every world, and no one waits a second, to the end
  // too.
  EXPECT_EQ(sends[2], 100);
  for (uint32_t id = 2; id <= 21; ++id) {
    EXPECT_LE(std::max(longest[id], 201 - last[id]), 20) << "player " << id;
  }
  // Twice as far, no more often.
  for (uint32_t id = 2; 2 * id - 1 <= 21; ++id) {
    EXPECT_GE(sends[id], sends[2 * id - 1]) << "player " << id;
  }
}

TEST_F(Budget, ANameGoesWithThePiecesFirstWorldWholeAfterEachFullOne) {
  // A player near, which goes every world, and one far, which waits.
  players_.emplace(2, PlayerAt(2, 2.0f, 0.0f, 100));
  players_.emplace(3, PlayerAt(3, 60.0f, 0.0f, 100));
  // New to the client, each goes with its name, full world or not.
  const std::size_t size = SizeOf(players_.at(2).Whole(true), {});
  Went went = Tick(size);
  EXPECT_EQ(went.named, std::set<uint32_t>{2});
  EXPECT_EQ(went.held_players, std::set<uint32_t>{3});
  for (int world = 0; world < 20 && !went.players.contains(3); ++world) {
    players_.insert_or_assign(2, PlayerAt(2, 2.0f, 0.0f, 101 + world));
    players_.insert_or_assign(3, PlayerAt(3, 60.0f, 0.0f, 101 + world));
    went = Tick(size);
  }
  ASSERT_TRUE(went.players.contains(3));
  EXPECT_TRUE(went.named.contains(3));

  // In a full world, the far one's held back, and its name waits for its
  // next world whole, which has it; the one after that doesn't.
  for (int world = 0; world < 20; ++world) {
    players_.insert_or_assign(2, PlayerAt(2, 2.0f, 0.0f, 50 + world));
    players_.insert_or_assign(3, PlayerAt(3, 60.0f, 0.0f, 50 + world));
    went = Tick(size, world == 0);
    if (world == 0) {
      EXPECT_TRUE(went.named.contains(2));
      ASSERT_TRUE(went.held_players.contains(3));
    }
    if (world > 0 && went.players.contains(3)) {
      break;
    }
  }
  ASSERT_TRUE(went.players.contains(3));
  EXPECT_TRUE(went.named.contains(3));
  for (int world = 0; world < 20; ++world) {
    players_.insert_or_assign(3, PlayerAt(3, 60.0f, 0.0f, 30 + world));
    went = Tick(10'000);
    ASSERT_TRUE(went.players.contains(3));
    EXPECT_FALSE(went.named.contains(3));
  }
}

TEST_F(Budget, OneStandingStillGoesWithItsNameOnceASecond) {
  players_.emplace(2, PlayerAt(2, 2.0f, 0.0f, 100));
  Went went = Tick(10'000, true);
  EXPECT_EQ(went.named, std::set<uint32_t>{2});
  // The client has it as it is, so it goes by its id in between.
  for (int world = 1; world < 20; ++world) {
    went = Tick(10'000);
    EXPECT_EQ(went.still_players, std::set<uint32_t>{2});
  }
  // And with its name in the next full world, in case the last was lost.
  went = Tick(10'000, true);
  EXPECT_EQ(went.named, std::set<uint32_t>{2});
}

TEST_F(Budget, TheIdsComeFirstInPiecesThatFitADatagram) {
  // Three hundred standing about, whom the client has.
  for (uint32_t id = 2; id <= 301; ++id) {
    players_.emplace(id, PlayerAt(id, static_cast<float>(id % 90),
                                  static_cast<float>(id / 90), 100));
  }
  Tick(100'000, true);
  // And one that changes.
  players_.insert_or_assign(2, PlayerAt(2, 2.0f, 0.0f, 99));
  const Went went = Tick(10'000);
  EXPECT_EQ(went.players, std::set<uint32_t>{2});
  EXPECT_EQ(went.still_players.size(), 299u);
  EXPECT_EQ(went.ids, (std::vector<std::size_t>{128, 128, 43}));
  EXPECT_TRUE(went.ids_first);
}

// The client (Parts) gets worlds through Split with datagrams lost and says
// late which it has whole. Whatever the budget held back, it keeps all in view,
// matches the server on the rest and has their names after a while.
TEST(BudgetedWorlds, NeverLoseAnyoneInViewAndHaveTheRestAsTheyAre) {
  std::mt19937 random(103);
  for (int run = 0; run < 10; ++run) {
    Remembered remembered;
    Parts client;
    Player you;
    std::vector<std::string> ids;
    Tally tally;
    // Sixty players and forty monsters round player 1, at the middle, each
    // walking or standing, and in view or not.
    struct Unit {
      float x = 0.0f;
      float z = 0.0f;
      uint32_t health = 100;
      bool in_view = true;
    };
    std::map<uint32_t, Unit> players;
    std::map<uint32_t, Unit> monsters;
    std::uniform_real_distribution<float> place(-90.0f, 90.0f);
    for (uint32_t id = 2; id <= 61; ++id) {
      players[id] = {.x = place(random), .z = place(random)};
    }
    for (uint32_t id = 1; id <= 40; ++id) {
      monsters[id] = {.x = place(random), .z = place(random)};
    }
    players[1] = {};
    int64_t seen = 0;
    // Since when the client's had each, and when each last went whole.
    std::map<uint32_t, int> had_since;
    std::map<uint32_t, int> monster_since;
    std::map<uint32_t, int> sent;
    for (int world = 1; world <= 400; ++world) {
      const int64_t at = world * 50'000;
      const bool full = world % 20 == 1;
      absl::flat_hash_map<uint32_t, Serialized> player_pieces;
      absl::flat_hash_map<uint32_t, Serialized> monster_pieces;
      View view;
      const auto step = [&random](Unit& unit) {
        if (random() % 3 != 0) {
          unit.x += static_cast<float>(random() % 7) * 0.1f - 0.3f;
          unit.z += static_cast<float>(random() % 7) * 0.1f - 0.3f;
        }
        if (random() % 10 == 0) {
          unit.health = 50 + random() % 50;
        }
        if (random() % 200 == 0) {
          unit.in_view = !unit.in_view;
        }
      };
      for (auto& [id, unit] : players) {
        if (id != 1) {
          step(unit);
        }
        if (unit.in_view || id == 1) {
          view.players.push_back(id);
          player_pieces.emplace(id, PlayerAt(id, unit.x, unit.z, unit.health));
        }
      }
      for (auto& [id, unit] : monsters) {
        step(unit);
        if (unit.in_view) {
          view.monsters.push_back(id);
          monster_pieces.emplace(id,
                                 MonsterAt(id, unit.x, unit.z, unit.health));
        }
      }
      remembered.Start(at, 1, seen, full,
                       view.players.size() + view.monsters.size());
      // From the middle of a cell near player 1, which moves from world to
      // world, as a player's does as they cross from one cell to the next.
      const Origin origin{.x_cm = (world % 5 - 2) * 3'200 + 1'600,
                          .z_cm = (world % 3 - 1) * 3'200 + 1'600};
      const std::vector<Piece> pieces =
          Choose(remembered, view, 1, you, player_pieces, monster_pieces,
                 origin, 600, ids, tally);
      const Went went = Read(pieces, origin);
      // No more than the budget and the last piece over it.
      ASSERT_LE(went.bytes, 600 + 40);
      protocol::World own;
      own.set_you(1);
      own.mutable_origin()->set_x_cm(origin.x_cm);
      own.mutable_origin()->set_z_cm(origin.z_cm);
      bool whole = true;
      for (const std::string& part : Split(pieces, origin, at)) {
        if (random() % 10 == 0) {
          whole = false;
          continue;
        }
        protocol::World datagram;
        ASSERT_TRUE(datagram.ParseFromString(part + own.SerializeAsString()));
        client.Add(datagram);
      }
      if (random() % 2 == 0) {
        seen = client.whole();
      }
      for (const uint32_t id : went.players) {
        sent[id] = world;
      }
      const protocol::World has = client.world();
      std::map<uint32_t, const protocol::Player*> has_players;
      std::map<uint32_t, const protocol::Monster*> has_monsters;
      for (const protocol::Player& player : has.players()) {
        has_players[player.id()] = &player;
      }
      for (const protocol::Monster& monster : has.monsters()) {
        has_monsters[monster.id()] = &monster;
      }
      for (const uint32_t id : view.players) {
        // Nobody the client had in view goes while they're in view.
        if (had_since.contains(id)) {
          ASSERT_TRUE(has_players.contains(id))
              << "run " << run << ", world " << world << ", player " << id;
        }
        if (!has_players.contains(id)) {
          continue;
        }
        had_since.emplace(id, world);
        // Unless held back, they're as the server has them.
        if (whole && !went.held_players.contains(id)) {
          const Unit& unit = players.at(id);
          const protocol::Player& player = *has_players.at(id);
          // To the centimetre, wherever the origin was as each came.
          ASSERT_EQ(player.x_cm(), Coordinate(unit.x).centimetres())
              << "world " << world << ", " << id;
          ASSERT_EQ(player.z_cm(), Coordinate(unit.z).centimetres())
              << "world " << world << ", " << id;
          ASSERT_EQ(player.health(), unit.health) << "world " << world;
        }
        // And their names come within a few seconds, a lost datagram or
        // two whatever.
        if (world - had_since.at(id) > 100) {
          ASSERT_FALSE(has_players.at(id)->name().empty())
              << "world " << world << ", player " << id;
        }
      }
      for (const uint32_t id : view.monsters) {
        if (monster_since.contains(id)) {
          ASSERT_TRUE(has_monsters.contains(id))
              << "run " << run << ", world " << world << ", monster " << id;
        }
        if (!has_monsters.contains(id)) {
          continue;
        }
        monster_since.emplace(id, world);
        if (whole && !went.held_monsters.contains(id)) {
          const Unit& unit = monsters.at(id);
          ASSERT_EQ(has_monsters.at(id)->x_cm(),
                    Coordinate(unit.x).centimetres())
              << "world " << world;
          ASSERT_EQ(has_monsters.at(id)->health(), unit.health);
        }
      }
      // Anyone who's left the view starts again when they're back.
      for (const auto& [id, unit] : players) {
        if (!unit.in_view && id != 1) {
          had_since.erase(id);
        }
      }
      for (const auto& [id, unit] : monsters) {
        if (!unit.in_view) {
          monster_since.erase(id);
        }
      }
    }
    // The budget held some back, and each player in view the whole run went
    // whole in the last second of it.
    EXPECT_GT(tally.held, 0u);
    for (const auto& [id, unit] : players) {
      if (id != 1 && had_since.contains(id) && had_since.at(id) < 300) {
        EXPECT_GE(sent[id], 380) << "run " << run << ", player " << id;
      }
    }
  }
}

}  // namespace
}  // namespace nanommo
