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

Remembered::Units& Note(Remembered& remembered,
                        const std::map<uint64_t, Hashes>& units) {
  HashedUnits now;
  for (const auto& [key, hashes] : units) {
    now.Add(key, hashes);
  }
  return remembered.Note(now);
}

bool HasRest(Remembered& remembered, uint32_t rest) {
  return Note(remembered, {{kKey, {.rest = rest}}}).rest.Has(0) != 0;
}

bool RestIsOnItsWay(Remembered& remembered, uint32_t rest) {
  const Remembered::Units& units = Note(remembered, {{kKey, {.rest = rest}}});
  return (units.rest.sent[0] & remembered.coming()) != 0;
}

void SendRest(Remembered& remembered, uint32_t rest) {
  Remembered::Units& units = Note(remembered, {{kKey, {.rest = rest}}});
  units.rest.Send(0);
  units.went[0] = MaskOf(true);
}

std::vector<uint64_t> Gone(const Remembered& remembered) {
  std::vector<uint64_t> keys;
  for (const auto& [key, since] : remembered.gone()) {
    keys.push_back(key);
  }
  return keys;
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
  remembered.Start(150, 1);
  EXPECT_TRUE(RestIsOnItsWay(remembered, 70));
  remembered.Heard(150);
  remembered.Start(200, 1);
  EXPECT_FALSE(RestIsOnItsWay(remembered, 70));
}

TEST(Remembered, WhatWentTooLongAgoIsntOnItsWay) {
  Remembered remembered;
  remembered.Start(50, 1);
  SendRest(remembered, 70);
  for (std::size_t world = 2; world <= Remembered::kMostWorlds; ++world) {
    remembered.Start(static_cast<int64_t>(world) * 50, 1);
    EXPECT_TRUE(RestIsOnItsWay(remembered, 70)) << world;
  }
  remembered.Start((Remembered::kMostWorlds + 1) * 50, 1);
  EXPECT_FALSE(RestIsOnItsWay(remembered, 70));
}

TEST(Remembered, ThePartsOfAUnitGoApart) {
  Remembered remembered;
  remembered.Start(100, 1);
  Remembered::Units& sent =
      Note(remembered, {{kKey, {.rest = 70, .name = 80, .place = 90}}});
  sent.rest.Send(0);
  sent.place.Send(0);
  remembered.Heard(100);
  remembered.Start(150, 1);
  const Remembered::Units& units =
      Note(remembered, {{kKey, {.rest = 70, .name = 80, .place = 91}}});
  EXPECT_TRUE(units.rest.Has(0));
  EXPECT_FALSE(units.name.Has(0));
  EXPECT_FALSE(units.place.Has(0));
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
  EXPECT_TRUE(remembered.gone().empty());
  remembered.Heard(100);
  remembered.Start(150, 1);
  Note(remembered, {});
  EXPECT_EQ(Gone(remembered), std::vector<uint64_t>{kKey});
  remembered.Start(200, 1);
  Note(remembered, {});
  EXPECT_EQ(Gone(remembered), std::vector<uint64_t>{kKey});
  remembered.Heard(150);
  remembered.Start(250, 1);
  EXPECT_TRUE(remembered.gone().empty());
}

TEST(Remembered, SaysNothingOfOneGoneThatNeverWent) {
  Remembered remembered;
  remembered.Start(100, 1);
  HasRest(remembered, 70);
  remembered.Heard(100);
  remembered.Start(150, 1);
  Note(remembered, {});
  EXPECT_TRUE(remembered.gone().empty());
}

TEST(Remembered, OneThatComesBackGoesAgainAndCanGoAgain) {
  Remembered remembered;
  remembered.Start(100, 1);
  SendRest(remembered, 70);
  remembered.Heard(100);
  remembered.Start(150, 1);
  Note(remembered, {});
  remembered.Start(200, 1);
  EXPECT_FALSE(HasRest(remembered, 70));
  EXPECT_TRUE(remembered.gone().empty());
  remembered.Start(250, 1);
  Note(remembered, {});
  EXPECT_EQ(Gone(remembered), std::vector<uint64_t>{kKey});
}

TEST(Remembered, UnitsKeepTheirStateAsOthersComeAndGo) {
  std::mt19937 random(7);
  Remembered remembered;
  std::map<uint64_t, float> priorities;
  for (int world = 1; world <= 200; ++world) {
    remembered.Start(world * 50, 1);
    std::map<uint64_t, Hashes> units;
    for (uint64_t key = 1; key <= 60; ++key) {
      if (random() % 8 != 0) {
        units[key] = {.rest = static_cast<uint32_t>(key)};
      }
    }
    Remembered::Units& known = Note(remembered, units);
    std::erase_if(priorities, [&units](const auto& unit) {
      return !units.contains(unit.first);
    });
    ASSERT_EQ(known.keys.size(), units.size());
    std::size_t i = 0;
    for (const auto& [key, hashes] : units) {
      ASSERT_EQ(known.keys[i], key);
      ASSERT_EQ(known.rest.hash[i], hashes.rest);
      ASSERT_EQ(known.priority[i], priorities[key]);
      known.priority[i] = priorities[key] = static_cast<float>(random() % 100);
      ++i;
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
      std::map<uint64_t, uint32_t> whole;
      std::set<uint64_t> gone;
    };
    std::vector<Sent> worlds;
    std::map<uint64_t, uint32_t> client;
    std::size_t delivered = 0;
    std::map<uint64_t, uint32_t> hashes;
    uint32_t copy = 1;
    int had = 0;
    for (int world = 1; world <= 300; ++world) {
      if (random() % 40 == 0) {
        copy = copy == 1 ? 2 : 1;
      }
      Sent sent{.at = world * 50};
      remembered.Start(sent.at, copy);
      sent.changes = remembered.has_world();
      std::map<uint64_t, Hashes> in_view;
      for (uint64_t key = 1; key <= 20; ++key) {
        if (random() % 10 == 0) {
          continue;
        }
        if (random() % 3 == 0) {
          hashes[key] = random() % 4;
        }
        in_view[key] = {.rest = hashes[key] + 10 * copy};
      }
      Remembered::Units& units = Note(remembered, in_view);
      for (std::size_t i = 0; i < units.keys.size(); ++i) {
        const uint64_t key = units.keys[i];
        const uint32_t hash = units.rest.hash[i];
        if (units.rest.Has(i) != 0) {
          ++had;
          ASSERT_TRUE(client.contains(key) && client.at(key) == hash)
              << "run " << run << ", world " << world << ", key " << key;
        } else if (random() % 2 == 0) {
          units.rest.Send(i);
          units.went[i] = MaskOf(true);
          sent.whole[key] = hash;
        }
        if (units.went[i] != 0) {
          sent.kept.insert(key);
        }
      }
      for (const uint64_t key : Gone(remembered)) {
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
