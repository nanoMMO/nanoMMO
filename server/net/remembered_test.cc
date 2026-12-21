#include "server/net/remembered.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <random>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

namespace nanommo {
namespace {
TEST(Remembered, AClientWithNoWorldGetsEverythingWhole) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  EXPECT_FALSE(remembered.Has(7, 70));
  remembered.Start(150, 1, 120);
  EXPECT_FALSE(remembered.Has(7, 70));
}

TEST(Remembered, WhatTheClientHasAsItIsGoesByItsId) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  EXPECT_FALSE(remembered.Has(7, 70));
  EXPECT_FALSE(remembered.Has(8, 80));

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
  remembered.Start(200, 1, 100);
  EXPECT_FALSE(remembered.Has(7, 70));
  remembered.Start(250, 1, 200);
  EXPECT_TRUE(remembered.Has(7, 70));
}

TEST(Remembered, WhatWasMissingFromAWorldSinceGoesWhole) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  remembered.Has(7, 70);
  remembered.Start(150, 1, 0);
  remembered.Start(200, 1, 100);
  EXPECT_FALSE(remembered.Has(7, 70));
}

TEST(Remembered, WhatsTheSameInEveryWorldSinceTheClientsIsOneLookup) {
  Remembered remembered;
  for (int64_t sent = 100; sent < 600; sent += 50) {
    remembered.Start(sent, 1, 100);
    EXPECT_EQ(remembered.Has(7, 70), sent > 100);
  }
}

TEST(Remembered, AWorldInAnotherCopyIsNoHelp) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  remembered.Has(7, 70);
  remembered.Start(150, 2, 100);
  EXPECT_FALSE(remembered.Has(7, 70));
  remembered.Start(200, 1, 100);
  EXPECT_FALSE(remembered.Has(7, 70));
  remembered.Start(250, 1, 200);
  EXPECT_TRUE(remembered.Has(7, 70));
}

TEST(Remembered, AWorldOlderThanTheMostRememberedIsNoHelp) {
  Remembered remembered;
  constexpr int64_t kWorlds = Remembered::kMostWorlds + 1;
  for (int64_t world = 1; world <= kWorlds; ++world) {
    remembered.Start(world * 50, 1, 0);
    remembered.Has(7, 70);
  }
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

TEST(Remembered, AHeldPieceIsntHadUntilItNextGoesWhole) {
  Remembered held;
  Remembered sent;
  for (Remembered* remembered : {&held, &sent}) {
    remembered->Start(100, 1, 0);
    remembered->Sent(remembered->Note(7, 70), false);
    remembered->Start(150, 1, 100);
    Remembered::Piece& piece = remembered->Note(7, 71);
    ASSERT_FALSE(remembered->Has(piece));
    if (remembered == &held) {
      remembered->Hold(piece);
    } else {
      remembered->Sent(piece, false);
    }
  }
  held.Start(200, 1, 150);
  EXPECT_FALSE(held.Has(7, 71));
  sent.Start(200, 1, 150);
  EXPECT_TRUE(sent.Has(7, 71));
  held.Start(250, 1, 200);
  EXPECT_TRUE(held.Has(7, 71));
}

TEST(Remembered, HoldingAPieceTheClientHasChangesNothing) {
  Remembered remembered;
  remembered.Start(100, 1, 0);
  remembered.Note(7, 70);
  remembered.Start(150, 1, 100);
  Remembered::Piece& piece = remembered.Note(7, 70);
  ASSERT_TRUE(remembered.Has(piece));
  remembered.Hold(piece);
  remembered.Start(200, 1, 150);
  EXPECT_TRUE(remembered.Has(7, 70));
}

TEST(Remembered, ANamesDueUntilItGoesWithItAndAgainEachFullWorld) {
  Remembered remembered;
  remembered.Start(100, 1, 0, true);
  Remembered::Piece* piece = &remembered.Note(7, 70);
  EXPECT_TRUE(remembered.Due(*piece));
  remembered.Sent(*piece, false);
  remembered.Start(150, 1, 0);
  piece = &remembered.Note(7, 70);
  EXPECT_TRUE(remembered.Due(*piece));
  remembered.Hold(*piece);
  remembered.Start(200, 1, 0);
  piece = &remembered.Note(7, 70);
  EXPECT_TRUE(remembered.Due(*piece));
  remembered.Sent(*piece, true);
  remembered.Start(250, 1, 0);
  piece = &remembered.Note(7, 70);
  EXPECT_FALSE(remembered.Due(*piece));
  EXPECT_TRUE(remembered.Due(remembered.Note(8, 80)));
  remembered.Start(300, 1, 0, true);
  EXPECT_TRUE(remembered.Due(remembered.Note(7, 70)));
}

TEST(Remembered, WhatNoteGivesStaysWhereItIsUntilTheNextWorld) {
  Remembered remembered;
  remembered.Start(100, 1, 0, false, 10);
  for (uint64_t key = 1; key <= 10; ++key) {
    remembered.Note(key, key * 10);
  }
  remembered.Start(150, 1, 0, false, 500);
  std::vector<Remembered::Piece*> pieces;
  for (uint64_t key = 1; key <= 500; ++key) {
    pieces.push_back(&remembered.Note(key, key * 10));
  }
  for (uint64_t key = 1; key <= 500; ++key) {
    EXPECT_EQ(pieces[key - 1]->hash, key * 10);
  }
}

constexpr Piece::Kind kPlayer = Piece::Kind::kPlayer;

TEST(Serialized, HashesItsPieceAndItsPlace) {
  const Position at{.x = 1.5f, .z = -2.0f};
  const Serialized one(kPlayer, at, "abc");
  EXPECT_EQ(one.piece, "abc");
  EXPECT_EQ(one.hash, Serialized(kPlayer, at, "abc").hash);
  EXPECT_NE(one.hash, Serialized(kPlayer, at, "abd").hash);
  EXPECT_NE(one.hash, Serialized(kPlayer, {.x = 1.5f}, "abc").hash);
  EXPECT_EQ(one.hash,
            Serialized(kPlayer, {.x = 1.504f, .z = -2.0f}, "abc").hash);
}

TEST(Serialized, HashesItsPieceWithoutItsName) {
  const Serialized one(kPlayer, {}, "abc", "abc and its name");
  EXPECT_EQ(one.named, "abc and its name");
  EXPECT_EQ(one.hash, Serialized(kPlayer, {}, "abc").hash);
}

TEST(Serialized, GoesWholeAtItsPlaceWithItsNameOrWithout) {
  const Serialized one(kPlayer, {.x = 1.5f, .z = -2.0f}, "abc",
                       "abc and its name");
  const Piece piece = one.Whole(false);
  EXPECT_EQ(piece.kind, kPlayer);
  EXPECT_EQ(piece.bytes, "abc");
  EXPECT_EQ(piece.x_cm, 150);
  EXPECT_EQ(piece.z_cm, -200);
  EXPECT_EQ(one.Whole(true).bytes, "abc and its name");
}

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
      if (random() % 40 == 0) {
        copy = copy == 1 ? 2 : 1;
      }
      if (random() % 3 != 0) {
        const std::size_t back = 1 + random() % 30;
        if (back < sent.size()) {
          seen = std::max(seen, sent[sent.size() - 1 - back]);
        }
      }
      remembered.Start(sent.back(), copy, seen);
      each.Start(sent.back(), copy, seen);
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

TEST(Remembered, NeverTakesAPieceHeldBackForOneTheClientHas) {
  std::mt19937 random(103);
  for (int run = 0; run < 50; ++run) {
    Remembered remembered;
    struct Sent {
      int64_t at = 0;
      uint32_t copy = 0;
      std::map<uint64_t, std::size_t> whole;
      std::vector<uint64_t> by_id;
    };
    std::vector<Sent> worlds;
    std::map<uint64_t, std::size_t> client;
    std::size_t delivered = 0;
    int64_t seen = 0;
    std::map<uint64_t, std::size_t> hashes;
    uint32_t copy = 1;
    for (int world = 1; world <= 300; ++world) {
      if (random() % 40 == 0) {
        copy = copy == 1 ? 2 : 1;
      }
      Sent sent{.at = world * 50, .copy = copy};
      remembered.Start(sent.at, copy, seen);
      for (uint64_t key = 1; key <= 20; ++key) {
        if (random() % 10 == 0) {
          continue;
        }
        if (random() % 3 == 0) {
          hashes[key] = random() % 4;
        }
        const std::size_t hash = hashes[key] + 10 * copy;
        Remembered::Piece& piece = remembered.Note(key, hash);
        if (remembered.Has(piece)) {
          ASSERT_TRUE(client.contains(key) && client.at(key) == hash)
              << "run " << run << ", world " << world << ", key " << key;
          sent.by_id.push_back(key);
        } else if (random() % 2 == 0) {
          remembered.Hold(piece);
          sent.by_id.push_back(key);
        } else {
          remembered.Sent(piece, false);
          sent.whole[key] = hash;
        }
      }
      worlds.push_back(std::move(sent));
      for (; delivered < worlds.size(); ++delivered) {
        if (random() % 4 == 0) {
          continue;
        }
        const Sent& got = worlds[delivered];
        std::map<uint64_t, std::size_t> kept = got.whole;
        for (const uint64_t key : got.by_id) {
          if (client.contains(key)) {
            kept[key] = client.at(key);
          }
        }
        client = std::move(kept);
        if (random() % 5 == 0) {
          seen = got.at;
        }
      }
    }
  }
}

}  // namespace
}  // namespace nanommo
