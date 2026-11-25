#include "server/remembered.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <random>
#include <vector>

#include "gtest/gtest.h"

namespace nanommo {
namespace {

TEST(Remembered, AClientWithNoWorldGetsEverythingWhole) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  EXPECT_FALSE(remembered.Has(7, 70));
  // It says it has one the server never sent: no help either.
  remembered.Start(150, 1, 120);
  EXPECT_FALSE(remembered.Has(7, 70));
}

TEST(Remembered, WhatTheClientHasAsItIsGoesByItsId) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  EXPECT_FALSE(remembered.Has(7, 70));
  EXPECT_FALSE(remembered.Has(8, 80));

  // The client has 100 whole: 7 is the same, 8 has changed, 9 is new.
  remembered.Start(150, 1, 100);
  EXPECT_TRUE(remembered.Has(7, 70));
  EXPECT_FALSE(remembered.Has(8, 81));
  EXPECT_FALSE(remembered.Has(9, 90));
}

TEST(Remembered, WhatChangedAndChangedBackSinceGoesWhole) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  remembered.Has(7, 70);
  remembered.Start(150, 1, 0);
  remembered.Has(7, 71);
  // The client has 100, and may have had 150, with the change: it needs 7.
  remembered.Start(200, 1, 100);
  EXPECT_FALSE(remembered.Has(7, 70));
  // Once it has 200, it has 7 as it is.
  remembered.Start(250, 1, 200);
  EXPECT_TRUE(remembered.Has(7, 70));
}

TEST(Remembered, WhatWasMissingFromAWorldSinceGoesWhole) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  remembered.Has(7, 70);
  // 150 hadn't 7, so a client that had it took 7 as gone.
  remembered.Start(150, 1, 0);
  remembered.Start(200, 1, 100);
  EXPECT_FALSE(remembered.Has(7, 70));
}

TEST(Remembered, WhatsTheSameInEveryWorldSinceTheClientsIsOneLookup) {
  Remembered remembered;
  // Ten worlds the same, and the client has the first.
  for (int64_t sent = 100; sent < 600; sent += 50) {
    remembered.Start(sent, 1, 100);
    EXPECT_EQ(remembered.Has(7, 70), sent > 100);
  }
}

TEST(Remembered, AWorldInAnotherCopyIsNoHelp) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  remembered.Has(7, 70);
  // Ids are a copy's own: 7 in copy 2 isn't 7 in copy 1.
  remembered.Start(150, 2, 100);
  EXPECT_FALSE(remembered.Has(7, 70));
  // And back in copy 1, the world it has from there is behind one in copy 2.
  remembered.Start(200, 1, 100);
  EXPECT_FALSE(remembered.Has(7, 70));
  remembered.Start(250, 1, 200);
  EXPECT_TRUE(remembered.Has(7, 70));
}

TEST(Remembered, AWorldOlderThanTheMostRememberedIsNoHelp) {
  Remembered remembered;
  // 21 worlds, 50 apart, with 7 the same in each.
  constexpr int64_t kWorlds = Remembered::kMostWorlds + 1;
  for (int64_t world = 1; world <= kWorlds; ++world) {
    remembered.Start(world * 50, 1, 0);
    remembered.Has(7, 70);
  }
  // From the next, the first is 21 worlds back, one more than it
  // remembers, and the second is the oldest it does.
  Remembered second = remembered;
  remembered.Start((kWorlds + 1) * 50, 1, 50);
  EXPECT_FALSE(remembered.Has(7, 70));
  second.Start((kWorlds + 1) * 50, 1, 100);
  EXPECT_TRUE(second.Has(7, 70));
}

TEST(Remembered, AClockThatStepsBackStartsAgain) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  remembered.Has(7, 70);
  remembered.Start(150, 1, 100);
  EXPECT_TRUE(remembered.Has(7, 70));
  remembered.Start(120, 1, 150);
  EXPECT_FALSE(remembered.Has(7, 70));
}

TEST(Serialized, HashesItsPiece) {
  const Serialized one("abc");
  EXPECT_EQ(one.piece, "abc");
  EXPECT_EQ(one.hash, Serialized("abc").hash);
  EXPECT_NE(one.hash, Serialized("abd").hash);
}

// What the server did before Remembered: kept each world's hashes, and
// looked at each world since the client's, a piece at a time. Remembered
// gives the same answers.
class EachWorld {
 public:
  void Start(int64_t sent, uint32_t copy, int64_t seen) {
    baseline_ = worlds_.end();
    if (const auto found = worlds_.find(seen);
        found != worlds_.end() && found->second.copy == copy) {
      baseline_ = found;
    }
    now_ = &worlds_[sent];
    now_->copy = copy;
    sent_ = sent;
    seen_ = seen;
  }

  bool Has(uint64_t key, std::size_t hash) {
    now_->pieces[key] = hash;
    bool same = baseline_ != worlds_.end();
    for (auto world = baseline_;
         same && world != worlds_.end() && world->first != sent_; ++world) {
      const auto before = world->second.pieces.find(key);
      same = world->second.copy == now_->copy &&
             before != world->second.pieces.end() && before->second == hash;
    }
    return same;
  }

  void End() {
    worlds_.erase(worlds_.begin(), worlds_.lower_bound(seen_));
    while (worlds_.size() > Remembered::kMostWorlds) {
      worlds_.erase(worlds_.begin());
    }
  }

 private:
  struct World {
    uint32_t copy = 0;
    std::map<uint64_t, std::size_t> pieces;
  };
  std::map<int64_t, World> worlds_;
  std::map<int64_t, World>::iterator baseline_;
  World* now_ = nullptr;
  int64_t sent_ = 0;
  int64_t seen_ = 0;
};

TEST(Remembered, AnswersAsLookingAtEachWorldSinceTheClientsDid) {
  std::mt19937 random(102);
  for (int run = 0; run < 50; ++run) {
    Remembered remembered;
    EachWorld each;
    std::vector<int64_t> sent;
    std::map<uint64_t, std::size_t> hashes;
    uint32_t copy = 1;
    int64_t seen = 0;
    for (int world = 1; world <= 300; ++world) {
      sent.push_back(world * 50);
      // Now and then the client goes to another copy, and comes back.
      if (random() % 40 == 0) {
        copy = copy == 1 ? 2 : 1;
      }
      // It says it has one of the last thirty, as a client a little or a
      // lot behind does, or nothing new; never one older than it said.
      if (random() % 3 != 0) {
        const std::size_t back = 1 + random() % 30;
        if (back < sent.size()) {
          seen = std::max(seen, sent[sent.size() - 1 - back]);
        }
      }
      remembered.Start(sent.back(), copy, seen);
      each.Start(sent.back(), copy, seen);
      // Twenty keys, each in most worlds, changing now and then.
      for (uint64_t key = 1; key <= 20; ++key) {
        if (random() % 10 == 0) {
          continue;
        }
        if (random() % 6 == 0) {
          hashes[key] = random() % 3;
        }
        const std::size_t hash = hashes[key];
        ASSERT_EQ(remembered.Has(key, hash), each.Has(key, hash))
            << "run " << run << ", world " << world << ", key " << key;
      }
      each.End();
    }
  }
}

}  // namespace
}  // namespace nanommo
