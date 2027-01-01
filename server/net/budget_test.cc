#include "server/net/budget.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "gtest/gtest.h"

#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "server/net/remembered.h"
#include "server/net/serialized.h"
#include "server/world/world.h"

namespace nanommo {
namespace {

Serialized PlayerAt(uint32_t id, float x, float z, uint32_t health,
                    int storey = 0) {
  protocol::Player player;
  player.set_id(id);
  player.set_health(health);
  player.set_name(absl::StrCat("player ", id));
  player.set_storey(storey);
  return Serialize(std::move(player), {.x = x, .z = z, .storey = storey});
}

Serialized MonsterAt(uint32_t id, float x, float z, uint32_t health,
                     int storey = 0) {
  protocol::Monster monster;
  monster.set_id(id);
  monster.set_health(health);
  monster.set_kind(1);
  monster.set_storey(storey);
  return Serialize(std::move(monster), {.x = x, .z = z, .storey = storey});
}

struct Went {
  std::set<uint32_t> players;
  std::set<uint32_t> monsters;
  std::set<uint32_t> named;
  std::set<uint32_t> moved_players;
  std::set<uint32_t> moved_monsters;
  std::set<uint32_t> still_players;
  std::set<uint32_t> still_monsters;
  std::set<uint32_t> held_players;
  std::set<uint32_t> held_monsters;
  std::set<uint32_t> gone_players;
  std::set<uint32_t> gone_monsters;
  std::size_t whole_bytes = 0;
  std::size_t moved_bytes = 0;
  std::vector<std::size_t> lists;
  bool lists_first = true;
  bool changes = false;
};

std::set<uint32_t> IdsOf(
    const google::protobuf::RepeatedField<int32_t>& moved) {
  std::set<uint32_t> ids;
  int32_t id = 0;
  for (int i = 0; i < moved.size(); i += 4) {
    id = moved[i] > 0 ? id + moved[i] : -moved[i];
    ids.insert(static_cast<uint32_t>(id));
  }
  return ids;
}

Went Read(const Chosen& chosen, Origin origin = {}) {
  Went went{.changes = chosen.changes};
  for (const Piece& each : chosen.pieces) {
    std::string bytes;
    AppendTo(bytes, each, origin);
    EXPECT_EQ(bytes.size(), SizeOf(each, origin));
    protocol::World piece;
    EXPECT_TRUE(piece.ParseFromString(bytes));
    if (each.kind == Piece::Kind::kWorld) {
      went.lists_first = went.lists_first && went.whole_bytes == 0;
      went.lists.push_back(bytes.size());
      went.moved_bytes +=
          piece.moved_players_size() > 0 || piece.moved_monsters_size() > 0
              ? bytes.size()
              : 0;
    } else {
      went.whole_bytes += bytes.size();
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
    const auto add = [](std::set<uint32_t>& ids, const auto& more) {
      ids.insert(more.begin(), more.end());
    };
    add(went.moved_players, IdsOf(piece.moved_players()));
    add(went.moved_monsters, IdsOf(piece.moved_monsters()));
    add(went.still_players, piece.still_players());
    add(went.still_monsters, piece.still_monsters());
    add(went.held_players, piece.held_players());
    add(went.held_monsters, piece.held_monsters());
    add(went.gone_players, piece.gone_players());
    add(went.gone_monsters, piece.gone_monsters());
  }
  return went;
}

class Budget : public testing::Test {
 protected:
  void Put(Serialized unit) {
    const uint64_t key = unit.key();
    units_.insert_or_assign(key, std::move(unit));
  }

  Went Tick(std::size_t budget, bool comes = true) {
    sent_ += 50'000;
    remembered_.Start(sent_, 1);
    std::vector<const Serialized*> in_view;
    in_view.reserve(units_.size());
    for (const auto& [key, unit] : units_) {
      in_view.push_back(&unit);
    }
    const Went went =
        Read(chooser_.Choose(remembered_, InView(std::move(in_view)), 1, you_,
                             {}, budget, changes_, tally_));
    if (comes) {
      remembered_.Heard(sent_);
    }
    return went;
  }

  Chooser chooser_;
  Remembered remembered_;
  Player you_;
  bool changes_ = true;
  std::map<uint64_t, Serialized> units_;
  Tally tally_;
  int64_t sent_ = 1'000'000;
};

TEST(Growth, IsRyzomsTenThousandOverTheDistanceInMillimetres) {
  EXPECT_FLOAT_EQ(Growth(1.0f), 10.0f);
  EXPECT_FLOAT_EQ(Growth(10.0f), 1.0f);
  EXPECT_FLOAT_EQ(Growth(100.0f), 0.1f);
  EXPECT_FLOAT_EQ(Growth(0.1f), 100.0f);
  EXPECT_FLOAT_EQ(Growth(0.0f), 100.0f);
}

TEST_F(Budget, WhatTheClientHasIsLeftOut) {
  for (uint32_t id = 2; id <= 6; ++id) {
    Put(PlayerAt(id, static_cast<float>(id), 0.0f, 100));
  }
  Went went = Tick(10'000);
  EXPECT_FALSE(went.changes);
  EXPECT_EQ(went.players, (std::set<uint32_t>{2, 3, 4, 5, 6}));
  EXPECT_EQ(went.named, went.players);

  Put(PlayerAt(2, 2.0f, 0.0f, 99));
  went = Tick(10'000);
  EXPECT_TRUE(went.changes);
  EXPECT_EQ(went.players, std::set<uint32_t>{2});
  EXPECT_TRUE(went.named.empty());
  EXPECT_TRUE(went.lists.empty());
  EXPECT_EQ(tally_.whole, 6u);
  EXPECT_EQ(tally_.still, 4u);
  EXPECT_EQ(tally_.held, 0u);
}

TEST_F(Budget, OneThatOnlyMovedGoesAsAPlace) {
  Put(PlayerAt(2, 2.0f, 0.0f, 100));
  Put(MonsterAt(2, 3.0f, 0.0f, 100));
  Tick(10'000);
  Put(PlayerAt(2, 2.5f, 0.0f, 100));
  Put(MonsterAt(2, 3.5f, 0.0f, 100));
  const Went went = Tick(10'000);
  EXPECT_EQ(went.moved_players, std::set<uint32_t>{2});
  EXPECT_EQ(went.moved_monsters, std::set<uint32_t>{2});
  EXPECT_TRUE(went.players.empty());
  EXPECT_TRUE(went.monsters.empty());
  EXPECT_EQ(tally_.moved, 2u);
}

TEST_F(Budget, OneThatOnlyChangedItsStoreyGoesAsAPlace) {
  Put(PlayerAt(2, 2.0f, 0.0f, 100));
  Put(MonsterAt(2, 3.0f, 0.0f, 100));
  Tick(10'000);
  EXPECT_TRUE(Tick(10'000).moved_players.empty());
  Put(PlayerAt(2, 2.0f, 0.0f, 100, 1));
  Put(MonsterAt(2, 3.0f, 0.0f, 100, -1));
  const Went went = Tick(10'000);
  EXPECT_EQ(went.moved_players, std::set<uint32_t>{2});
  EXPECT_EQ(went.moved_monsters, std::set<uint32_t>{2});
  EXPECT_TRUE(went.players.empty());
  EXPECT_TRUE(went.monsters.empty());
}

TEST_F(Budget, APlaceGoesUntilTheClientHasIt) {
  Put(PlayerAt(2, 2.0f, 0.0f, 100));
  Tick(10'000);
  Put(PlayerAt(2, 2.5f, 0.0f, 100));
  EXPECT_EQ(Tick(10'000, false).moved_players, std::set<uint32_t>{2});
  EXPECT_EQ(Tick(10'000, true).moved_players, std::set<uint32_t>{2});
  EXPECT_TRUE(Tick(10'000).moved_players.empty());
}

TEST_F(Budget, WhatChangedGoesOnceAndAgainWhenItsWorldIsLost) {
  Put(PlayerAt(2, 2.0f, 0.0f, 100));
  Tick(10'000);
  Put(PlayerAt(2, 2.0f, 0.0f, 99));
  EXPECT_EQ(Tick(10'000, false).players, std::set<uint32_t>{2});
  EXPECT_TRUE(Tick(10'000, false).players.empty());
  EXPECT_TRUE(Tick(10'000, true).players.empty());
  EXPECT_EQ(Tick(10'000).players, std::set<uint32_t>{2});
  EXPECT_TRUE(Tick(10'000).players.empty());
}

TEST_F(Budget, WhatChangedInTheFightGoesUntilTheClientHasIt) {
  you_.target_player = 2;
  Put(PlayerAt(2, 2.0f, 0.0f, 100));
  Tick(10'000);
  Put(PlayerAt(2, 2.0f, 0.0f, 99));
  EXPECT_EQ(Tick(10'000, false).players, std::set<uint32_t>{2});
  EXPECT_EQ(Tick(10'000, true).players, std::set<uint32_t>{2});
  EXPECT_TRUE(Tick(10'000).players.empty());
}

TEST_F(Budget, ThoseGoneAreToldUntilTheClientKnows) {
  Put(PlayerAt(2, 2.0f, 0.0f, 100));
  Put(PlayerAt(3, 3.0f, 0.0f, 100));
  Put(MonsterAt(3, 3.0f, 0.0f, 100));
  Tick(10'000);
  units_.erase(3);
  units_.erase(kMonsterKeys + 3);
  Went went = Tick(10'000, false);
  EXPECT_EQ(went.gone_players, std::set<uint32_t>{3});
  EXPECT_EQ(went.gone_monsters, std::set<uint32_t>{3});
  went = Tick(10'000, true);
  EXPECT_EQ(went.gone_players, std::set<uint32_t>{3});
  EXPECT_TRUE(Tick(10'000).gone_players.empty());
}

TEST_F(Budget, YourOwnUnitGoesForItsNameAlone) {
  Put(PlayerAt(1, 0.0f, 0.0f, 100));
  EXPECT_EQ(Tick(10'000).named, std::set<uint32_t>{1});
  Put(PlayerAt(1, 0.5f, 0.0f, 99));
  const Went went = Tick(10'000);
  EXPECT_TRUE(went.players.empty());
  EXPECT_TRUE(went.moved_players.empty());
}

TEST_F(Budget, AnOlderClientGetsUnitsWholeAndTheRestByTheirIds) {
  changes_ = false;
  for (uint32_t id = 2; id <= 6; ++id) {
    Put(PlayerAt(id, static_cast<float>(id), 0.0f, 100));
  }
  Put(MonsterAt(2, 90.0f, 0.0f, 100));
  Tick(10'000);
  Put(PlayerAt(2, 2.5f, 0.0f, 100));
  Put(MonsterAt(2, 91.0f, 0.0f, 100));
  units_.erase(6);
  const Went went = Tick(1);
  EXPECT_FALSE(went.changes);
  EXPECT_EQ(went.players, std::set<uint32_t>{2});
  EXPECT_EQ(went.still_players, (std::set<uint32_t>{3, 4, 5}));
  EXPECT_EQ(went.held_monsters, std::set<uint32_t>{2});
  EXPECT_TRUE(went.moved_players.empty());
  EXPECT_TRUE(went.gone_players.empty());
  Put(PlayerAt(3, 3.0f, 0.0f, 99));
  EXPECT_TRUE(Tick(10'000, false).players.contains(3));
  EXPECT_TRUE(Tick(10'000, false).players.contains(3));
}

TEST_F(Budget, OneThatHasntGoneYetIsntHeldBack) {
  Put(MonsterAt(2, 2.0f, 0.0f, 100));
  Put(MonsterAt(3, 60.0f, 0.0f, 100));
  for (const bool changes : {true, false}) {
    changes_ = changes;
    remembered_ = {};
    const Went went = Tick(1);
    EXPECT_EQ(went.monsters, std::set<uint32_t>{2});
    EXPECT_TRUE(went.held_monsters.empty());
  }
}

TEST_F(Budget, TheNearestGoFirstUntilTheBudgetsSpent) {
  for (uint32_t id = 2; id <= 11; ++id) {
    Put(PlayerAt(id, 2.0f * (id - 1), 0.0f, 100));
  }
  Tick(10'000);
  for (uint32_t id = 2; id <= 11; ++id) {
    Put(PlayerAt(id, 2.0f * (id - 1), 0.0f, 99));
  }
  const std::size_t size = SizeOf(units_.at(2).Whole(false), {});
  const Went went = Tick(3 * size);
  EXPECT_EQ(went.players, (std::set<uint32_t>{2, 3, 4}));
  EXPECT_EQ(went.whole_bytes, 3 * size);
  EXPECT_EQ(tally_.held, 7u);
}

TEST_F(Budget, PlacesGoFirstForThreeQuartersOfIt) {
  for (uint32_t id = 2; id <= 401; ++id) {
    Put(PlayerAt(id, 0.2f * static_cast<float>(id), 0.0f, 100));
  }
  for (int world = 0; world < 5; ++world) {
    Tick(100'000);
  }
  for (uint32_t id = 2; id <= 401; ++id) {
    Put(PlayerAt(id, 0.2f * static_cast<float>(id), 1.0f, 99));
  }
  const Went went = Tick(2'000);
  EXPECT_EQ(went.moved_players.size() + went.players.size(),
            (1'500 + kMovedSize - 1) / kMovedSize);
  EXPECT_LE(went.moved_bytes, 1'600u);
  EXPECT_LE(went.moved_bytes + went.whole_bytes, 2'100u);
  EXPECT_TRUE(went.moved_players.contains(*went.players.rbegin() + 1));
  EXPECT_EQ(went.held_players.size() + went.players.size() +
                went.moved_players.size(),
            400u);
}

TEST_F(Budget, ThoseOfOnePriorityFillTheRoomAndNoMore) {
  for (uint32_t id = 2; id <= 101; ++id) {
    Put(PlayerAt(id, 10.0f, 0.0f, 100));
  }
  for (int world = 0; world < 5; ++world) {
    Tick(100'000);
  }
  std::set<uint32_t> moved;
  for (int world = 1; world <= 4; ++world) {
    for (uint32_t id = 2; id <= 101; ++id) {
      Put(PlayerAt(id, 10.0f, static_cast<float>(world % 2), 100));
    }
    const Went went = Tick(25 * kMovedSize);
    EXPECT_EQ(went.moved_players.size(), 25u);
    EXPECT_EQ(went.held_players.size(), 75u);
    moved.insert(went.moved_players.begin(), went.moved_players.end());
  }
  EXPECT_EQ(moved.size(), 100u);
}

TEST_F(Budget, TheLastToGoCanGoOverTheBudget) {
  Put(PlayerAt(2, 5.0f, 0.0f, 100));
  Put(PlayerAt(3, 10.0f, 0.0f, 100));
  EXPECT_EQ(Tick(1).players, std::set<uint32_t>{2});
  EXPECT_EQ(tally_.held, 1u);
}

TEST_F(Budget, ThoseInThePlayersFightGoWhateverTheBudget) {
  you_.target = 3;
  you_.target_player = 2;
  const auto after = [](Serialized unit, uint32_t whom) {
    unit.after = whom;
    return unit;
  };
  const auto reaching = [](Serialized unit, float reach) {
    unit.reach = reach;
    return unit;
  };
  Put(PlayerAt(1, 0.0f, 0.0f, 100));
  Put(PlayerAt(2, 30.0f, 0.0f, 100));
  Put(MonsterAt(3, 30.0f, 0.0f, 100));
  Put(after(MonsterAt(4, 40.0f, 0.0f, 100), 1));
  Put(after(MonsterAt(5, 40.0f, 0.0f, 100), 9));
  Put(after(PlayerAt(6, 40.0f, 0.0f, 100), 1));
  Put(after(PlayerAt(7, 40.0f, 0.0f, 100), 9));
  Put(reaching(MonsterAt(8, 4.0f, 0.0f, 100), 5.0f));
  Put(reaching(MonsterAt(9, 6.0f, 0.0f, 100), 5.0f));

  const Went went = Tick(0);
  EXPECT_EQ(went.players, (std::set<uint32_t>{1, 2, 6}));
  EXPECT_EQ(went.monsters, (std::set<uint32_t>{3, 4, 8}));
  EXPECT_EQ(tally_.held, 3u);
}

TEST_F(Budget, EachGoesInItsTurnTheNearerTheMoreOften) {
  for (uint32_t id = 2; id <= 21; ++id) {
    Put(PlayerAt(id, 2.0f * (id - 1), 0.0f, 100));
  }
  Tick(10'000);
  const std::size_t size = SizeOf(units_.at(2).Whole(false), {});
  std::map<uint32_t, int> sends;
  std::map<uint32_t, int> last;
  std::map<uint32_t, int> longest;
  for (int world = 1; world <= 200; ++world) {
    for (uint32_t id = 2; id <= 21; ++id) {
      Put(PlayerAt(id, 2.0f * (id - 1), 0.0f, 100 + world % 20));
    }
    for (const uint32_t id : Tick(5 * size).players) {
      if (world > 100) {
        ++sends[id];
        longest[id] = std::max(longest[id], world - last[id]);
      }
      last[id] = world;
    }
  }
  EXPECT_EQ(sends[2], 100);
  for (uint32_t id = 2; id <= 21; ++id) {
    EXPECT_LE(std::max(longest[id], 201 - last[id]), 20) << "player " << id;
  }
  for (uint32_t id = 2; 2 * id - 1 <= 21; ++id) {
    EXPECT_GE(sends[id], sends[2 * id - 1]) << "player " << id;
  }
}

TEST_F(Budget, ANameWaitsForItsTurnAndGoesOnce) {
  Put(PlayerAt(2, 2.0f, 0.0f, 100));
  Put(PlayerAt(3, 60.0f, 0.0f, 100));
  const std::size_t size = SizeOf(units_.at(2).Whole(true), {});
  EXPECT_EQ(Tick(size).named, std::set<uint32_t>{2});
  EXPECT_EQ(Tick(size).named, std::set<uint32_t>{3});
  for (uint32_t world = 0; world < 40; ++world) {
    Put(PlayerAt(3, 60.0f, 0.0f, 30 + world));
    const Went went = Tick(10'000);
    EXPECT_EQ(went.players, std::set<uint32_t>{3});
    EXPECT_TRUE(went.named.empty());
  }
}

TEST_F(Budget, TheListsComeFirstAndFitADatagram) {
  changes_ = false;
  for (uint32_t id = 2; id <= 301; ++id) {
    Put(PlayerAt(id, static_cast<float>(id % 90), static_cast<float>(id / 90),
                 100));
  }
  Tick(100'000);
  Put(PlayerAt(2, 2.0f, 0.0f, 99));
  const Went went = Tick(10'000);
  EXPECT_EQ(went.players, std::set<uint32_t>{2});
  EXPECT_EQ(went.still_players.size(), 299u);
  EXPECT_EQ(went.lists.size(), 3u);
  EXPECT_TRUE(went.lists_first);
  EXPECT_LE(*std::ranges::max_element(went.lists), kMaxDatagramSize / 2);
}

struct Truth {
  float x = 0.0f;
  float z = 0.0f;
  uint32_t health = 100;
  int storey = 0;
  bool in_view = true;
};

class BudgetedWorlds : public testing::TestWithParam<bool> {
 protected:
  void Move(std::mt19937& random) {
    for (auto& [key, unit] : units_) {
      if (random() % 3 != 0) {
        unit.x += static_cast<float>(random() % 7) * 0.1f - 0.3f;
        unit.z += static_cast<float>(random() % 7) * 0.1f - 0.3f;
      }
      if (random() % 10 == 0) {
        unit.health = 50 + random() % 50;
      }
      if (random() % 10 == 0) {
        unit.storey = static_cast<int>(random() % 6) - 1;
      }
      if (key != 1 && random() % 100 == 0) {
        unit.in_view = !unit.in_view;
      }
    }
  }

  std::map<uint64_t, Serialized> SerializeThoseInView() const {
    std::map<uint64_t, Serialized> in_view;
    for (const auto& [key, unit] : units_) {
      if (unit.in_view) {
        const auto id = static_cast<uint32_t>(key % kMonsterKeys);
        in_view.emplace(
            key, key < kMonsterKeys
                     ? PlayerAt(id, unit.x, unit.z, unit.health, unit.storey)
                     : MonsterAt(id, unit.x, unit.z, unit.health, unit.storey));
      }
    }
    return in_view;
  }

  std::map<uint64_t, Truth> units_;
};

std::map<uint64_t, Truth> Has(const protocol::World& world,
                              std::set<uint64_t>& named) {
  std::map<uint64_t, Truth> has;
  for (const protocol::Player& player : world.players()) {
    has[player.id()] = {player.drawn_x(), player.drawn_z(), player.health(),
                        player.storey()};
    if (!player.name().empty()) {
      named.insert(player.id());
    }
  }
  for (const protocol::Monster& monster : world.monsters()) {
    const uint64_t key = kMonsterKeys + monster.id();
    has[key] = {monster.drawn_x(), monster.drawn_z(), monster.health(),
                monster.storey()};
    if (monster.kind() != 0) {
      named.insert(key);
    }
  }
  return has;
}

TEST_P(BudgetedWorlds, KeepAllInViewWhereTheyAreThoughSomeAreLost) {
  constexpr int kWorlds = 400;
  constexpr int kQuiet = 80;
  std::mt19937 random(103);
  for (int run = 0; run < 20; ++run) {
    std::uniform_real_distribution<float> place(-90.0f, 90.0f);
    units_.clear();
    units_[1] = {};
    for (uint32_t id = 2; id <= 61; ++id) {
      units_[id] = {.x = place(random), .z = place(random)};
      units_[kMonsterKeys + id] = {.x = place(random), .z = place(random)};
    }
    Chooser chooser;
    Remembered remembered;
    Parts client;
    Tally tally;
    std::set<uint64_t> had;
    for (int world = 1; world <= kWorlds + kQuiet; ++world) {
      const bool quiet = world > kWorlds;
      if (!quiet) {
        Move(random);
      }
      const std::map<uint64_t, Serialized> units = SerializeThoseInView();
      std::vector<const Serialized*> in_view;
      in_view.reserve(units.size());
      for (const auto& [key, unit] : units) {
        in_view.push_back(&unit);
      }
      const int64_t sent = world * 50'000;
      remembered.Start(sent, 1);
      const Origin origin{.x_cm = (world % 5 - 2) * 3'200 + 1'600,
                          .z_cm = (world % 3 - 1) * 3'200 + 1'600};
      const Chosen chosen =
          chooser.Choose(remembered, InView(std::move(in_view)), 1, {}, origin,
                         600, GetParam(), tally);
      const Went went = Read(chosen, origin);
      ASSERT_LE(went.whole_bytes + went.moved_bytes, 750u);

      protocol::World own;
      own.set_you(1);
      own.set_changes(chosen.changes);
      own.mutable_origin()->set_x_cm(origin.x_cm);
      own.mutable_origin()->set_z_cm(origin.z_cm);
      protocol::Player& you = *own.add_players();
      you.set_id(1);
      you.set_x_cm(units.at(1).at.x.centimetres() - origin.x_cm);
      you.set_z_cm(units.at(1).at.z.centimetres() - origin.z_cm);
      you.set_health(units_.at(1).health);
      you.set_storey(units_.at(1).storey);
      bool whole = true;
      for (const std::string& part :
           Split(chosen.pieces, origin, sent, own.ByteSizeLong(), 400)) {
        if (!quiet && random() % 10 == 0) {
          whole = false;
          continue;
        }
        protocol::World datagram;
        ASSERT_TRUE(datagram.ParseFromString(part + own.SerializeAsString()));
        client.Add(datagram);
      }
      if (random() % 2 == 0) {
        protocol::Input input;
        client.TellSeen(input);
        remembered.Heard(input.seen());
        if (GetParam()) {
          for (const uint32_t before : input.seen_before()) {
            remembered.Heard(input.seen() - before);
          }
        }
      }

      std::set<uint64_t> named;
      const std::map<uint64_t, Truth> has = Has(client.world(), named);
      std::erase_if(had, [&](uint64_t key) { return !units.contains(key); });
      for (const uint64_t key : had) {
        ASSERT_TRUE(has.contains(key))
            << "run " << run << ", world " << world << ", unit " << key;
      }
      for (const auto& [key, unit] : has) {
        if (units.contains(key)) {
          had.insert(key);
        } else {
          ASSERT_FALSE(whole)
              << "run " << run << ", world " << world << ", unit " << key;
          continue;
        }
        const auto id = static_cast<uint32_t>(key % kMonsterKeys);
        const std::set<uint32_t>& held =
            key < kMonsterKeys ? went.held_players : went.held_monsters;
        if (whole && !held.contains(id)) {
          ASSERT_EQ(Coordinate(unit.x).centimetres(),
                    units.at(key).at.x.centimetres())
              << "run " << run << ", world " << world << ", unit " << key;
          ASSERT_EQ(Coordinate(unit.z).centimetres(),
                    units.at(key).at.z.centimetres())
              << "run " << run << ", world " << world << ", unit " << key;
          ASSERT_EQ(unit.storey, units.at(key).at.storey)
              << "run " << run << ", world " << world << ", unit " << key;
        }
      }
      if (world == kWorlds + kQuiet) {
        ASSERT_EQ(has.size(), units.size());
        ASSERT_EQ(named.size(), units.size());
        for (const auto& [key, unit] : has) {
          ASSERT_EQ(unit.health, units_.at(key).health)
              << "run " << run << ", unit " << key;
        }
        ASSERT_TRUE(!GetParam() || went.lists.empty());
      }
    }
  }
}

INSTANTIATE_TEST_SUITE_P(OlderAndNewerClients, BudgetedWorlds, testing::Bool());

}  // namespace
}  // namespace nanommo
