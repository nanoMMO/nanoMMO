#include "server/net/remembered.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <random>
#include <set>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

namespace nanommo {
namespace {

constexpr uint64_t kKey = 7;

bool HasRest(Remembered& remembered, std::size_t rest) {
  return remembered.Note(kKey, {.rest = rest}).rest.has;
}

void SendRest(Remembered& remembered, std::size_t rest) {
  Remembered::Unit& unit = remembered.Note(kKey, {.rest = rest});
  Remembered::Send(unit.rest);
  unit.went = true;
}

TEST(Remembered, AClientThatHasntSaidSoHasNothing) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  remembered.Start(150, 1);
  EXPECT_FALSE(HasRest(remembered, 70));
  EXPECT_FALSE(remembered.has_world());
}

TEST(Remembered, AClientHasWhatWentInAWorldItHas) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  remembered.Heard(100);
  remembered.Start(150, 1);
  EXPECT_TRUE(remembered.has_world());
  EXPECT_TRUE(HasRest(remembered, 70));
  remembered.Start(200, 1);
  EXPECT_FALSE(HasRest(remembered, 71));
}

TEST(Remembered, AWorldThatCameSaysNothingOfOneThatDidnt) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  remembered.Start(150, 1);
  HasRest(remembered, 70);
  remembered.Heard(150);
  remembered.Start(200, 1);
  EXPECT_FALSE(HasRest(remembered, 70));
}

TEST(Remembered, WhatChangedAndChangedBackHasToGoAgain) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  remembered.Start(150, 1);
  SendRest(remembered, 71);
  remembered.Start(200, 1);
  remembered.Heard(100);
  EXPECT_FALSE(HasRest(remembered, 70));
}

TEST(Remembered, WhatWentIsOnItsWayUntilALaterWorldIsHeardOf) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  EXPECT_FALSE(remembered.OnItsWay(remembered.Note(8, {}).rest));
  remembered.Start(150, 1);
  EXPECT_TRUE(remembered.OnItsWay(remembered.Note(kKey, {.rest = 70}).rest));
  remembered.Heard(150);
  remembered.Start(200, 1);
  EXPECT_FALSE(remembered.OnItsWay(remembered.Note(kKey, {.rest = 70}).rest));
}

TEST(Remembered, WhatWentTooLongAgoIsntOnItsWay) {
  Remembered remembered;
  remembered.Start(50, 1);
  SendRest(remembered, 70);
  for (std::size_t world = 2; world <= Remembered::kMostWorlds; ++world) {
    remembered.Start(static_cast<int64_t>(world) * 50, 1);
    EXPECT_TRUE(remembered.OnItsWay(remembered.Note(kKey, {.rest = 70}).rest))
        << world;
  }
  remembered.Start((Remembered::kMostWorlds + 1) * 50, 1);
  EXPECT_FALSE(remembered.OnItsWay(remembered.Note(kKey, {.rest = 70}).rest));
}

TEST(Remembered, ThePartsOfAUnitGoApart) {
  Remembered remembered;
  remembered.Start(100, 1);
  Remembered::Unit& sent =
      remembered.Note(kKey, {.rest = 70, .name = 80, .place = 90});
  Remembered::Send(sent.rest);
  Remembered::Send(sent.place);
  remembered.Heard(100);
  remembered.Start(150, 1);
  const Remembered::Unit& unit =
      remembered.Note(kKey, {.rest = 70, .name = 80, .place = 91});
  EXPECT_TRUE(unit.rest.has);
  EXPECT_FALSE(unit.name.has);
  EXPECT_FALSE(unit.place.has);
}

TEST(Remembered, AWorldInAnotherCopyIsNoHelp) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  remembered.Heard(100);
  remembered.Start(150, 2);
  EXPECT_FALSE(HasRest(remembered, 70));
  remembered.Heard(100);
  remembered.Start(200, 1);
  EXPECT_FALSE(HasRest(remembered, 70));
  EXPECT_FALSE(remembered.has_world());
}

TEST(Remembered, AClockThatStepsBackStartsAgain) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  remembered.Heard(100);
  remembered.Start(150, 1);
  EXPECT_TRUE(HasRest(remembered, 70));
  remembered.Start(120, 1);
  EXPECT_FALSE(HasRest(remembered, 70));
}

TEST(Remembered, TellsWhosGoneUntilTheClientHasAWorldWithoutThem) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  EXPECT_TRUE(remembered.Gone().empty());
  remembered.Heard(100);
  remembered.Start(150, 1);
  EXPECT_EQ(remembered.Gone(), std::vector<uint64_t>{kKey});
  remembered.Start(200, 1);
  EXPECT_EQ(remembered.Gone(), std::vector<uint64_t>{kKey});
  remembered.Heard(150);
  remembered.Start(250, 1);
  EXPECT_TRUE(remembered.Gone().empty());
}

TEST(Remembered, SaysNothingOfOneGoneThatNeverWent) {
  Remembered remembered;
  remembered.Start(100, 1);
  HasRest(remembered, 70);
  remembered.Heard(100);
  remembered.Start(150, 1);
  EXPECT_TRUE(remembered.Gone().empty());
}

TEST(Remembered, OneThatComesBackGoesAgainAndCanGoAgain) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  remembered.Heard(100);
  remembered.Start(150, 1);
  remembered.Gone();
  remembered.Start(200, 1);
  EXPECT_FALSE(HasRest(remembered, 70));
  EXPECT_TRUE(remembered.Gone().empty());
  remembered.Start(250, 1);
  EXPECT_EQ(remembered.Gone(), std::vector<uint64_t>{kKey});
}

TEST(Remembered, WhatNoteGivesStaysWhereItIsUntilTheNextWorld) {
  Remembered remembered;
  for (int64_t world = 1; world <= 3; ++world) {
    remembered.Start(world * 50, 1);
    std::vector<Remembered::Unit*> units;
    for (uint64_t key = 1; key <= 500; ++key) {
      units.push_back(&remembered.Note(key + 100 * world, {.rest = key}));
      units.back()->went = true;
    }
    remembered.Gone();
    for (uint64_t key = 1; key <= 500; ++key) {
      EXPECT_EQ(units[key - 1]->rest.hash, key);
    }
  }
}

TEST(Remembered, TakesTheClientToHaveWhatItHas) {
  std::mt19937 random(103);
  for (int run = 0; run < 50; ++run) {
    Remembered remembered;
    struct Sent {
      int64_t at = 0;
      bool changes = false;
      std::set<uint64_t> kept;
      std::map<uint64_t, std::size_t> whole;
      std::set<uint64_t> gone;
    };
    std::vector<Sent> worlds;
    std::map<uint64_t, std::size_t> client;
    std::size_t delivered = 0;
    std::map<uint64_t, std::size_t> hashes;
    uint32_t copy = 1;
    int had = 0;
    for (int world = 1; world <= 300; ++world) {
      if (random() % 40 == 0) {
        copy = copy == 1 ? 2 : 1;
      }
      Sent sent{.at = world * 50};
      remembered.Start(sent.at, copy);
      sent.changes = remembered.has_world();
      std::set<uint64_t> in_view;
      for (uint64_t key = 1; key <= 20; ++key) {
        if (random() % 10 == 0) {
          continue;
        }
        in_view.insert(key);
        if (random() % 3 == 0) {
          hashes[key] = random() % 4;
        }
        const std::size_t hash = hashes[key] + 10 * copy;
        Remembered::Unit& unit = remembered.Note(key, {.rest = hash});
        if (unit.rest.has) {
          ++had;
          ASSERT_TRUE(client.contains(key) && client.at(key) == hash)
              << "run " << run << ", world " << world << ", key " << key;
        } else if (random() % 2 == 0) {
          Remembered::Send(unit.rest);
          unit.went = true;
          sent.whole[key] = hash;
        }
        if (unit.went) {
          sent.kept.insert(key);
        }
      }
      for (const uint64_t key : remembered.Gone()) {
        ASSERT_FALSE(in_view.contains(key));
        sent.gone.insert(key);
      }
      worlds.push_back(std::move(sent));
      while (delivered < worlds.size() && random() % 3 != 0) {
        const Sent& got = worlds[delivered++];
        if (random() % 4 == 0) {
          continue;
        }
        if (!got.changes) {
          std::erase_if(client, [&got](const auto& unit) {
            return !got.kept.contains(unit.first);
          });
        }
        for (const uint64_t key : got.gone) {
          client.erase(key);
        }
        for (const auto& [key, hash] : got.whole) {
          client[key] = hash;
        }
        if (random() % 5 != 0) {
          remembered.Heard(got.at);
        }
        if (delivered == worlds.size() && got.changes) {
          for (const auto& [key, hash] : client) {
            ASSERT_TRUE(in_view.contains(key))
                << "run " << run << ", world " << world << ", key " << key;
          }
        }
      }
    }
    EXPECT_GT(had, 100);
  }
}

}  // namespace
}  // namespace nanommo
