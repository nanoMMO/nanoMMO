#include "client/sound/takes.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

#include "gtest/gtest.h"

#include "client/sound/synth.h"

namespace {

using nanommo::Samples;
using nanommo::Stereo;
using nanommo::Take;
using nanommo::Takes;

constexpr Takes::Key kKey = {1, 2, 3, 4};

Stereo OfSeed(uint32_t seed) {
  return {.left = Samples(100, static_cast<float>(seed % 1000) / 1000.0f)};
}

}  // namespace

TEST(Takes, MakesThemAsThereIsTime) {
  Takes takes(Takes::On::kWork);
  int calls = 0;

  takes.Want(kKey, 3, [&](uint32_t seed) {
    ++calls;
    return OfSeed(seed);
  });
  EXPECT_EQ(calls, 0);
  EXPECT_EQ(takes.Next(kKey), nullptr);

  takes.Work(0.0f);
  EXPECT_EQ(calls, 1);
  EXPECT_NE(takes.Next(kKey), nullptr);

  takes.Finish();
  EXPECT_EQ(calls, 3);
  EXPECT_EQ(takes.made(), 3);
  EXPECT_EQ(takes.bytes(), std::size_t{3 * 100 * 2});
}

TEST(Takes, MakesOneOnTheSpotWhenItCannotWait) {
  Takes takes(Takes::On::kWork);
  takes.Want(kKey, 4, OfSeed);

  EXPECT_NE(takes.Now(kKey), nullptr);
  EXPECT_EQ(takes.made(), 1);
  EXPECT_EQ(takes.Now({9, 9, 9, 9}), nullptr);
}

TEST(Takes, PlaysAnotherTakeThanTheLast) {
  Takes takes(Takes::On::kWork);
  takes.Want(kKey, 4, OfSeed);
  takes.Finish();

  std::set<Take> played;
  Take last;
  for (int i = 0; i < 40; ++i) {
    const Take take = takes.Next(kKey);
    EXPECT_NE(take, last);
    played.insert(take);
    last = take;
  }

  EXPECT_EQ(played.size(), 4u);
}

TEST(Takes, WantsTheSameThingOnce) {
  Takes takes(Takes::On::kThread);
  for (int i = 0; i < 5; ++i) {
    takes.Want(kKey, 2, OfSeed);
  }

  takes.Finish();

  EXPECT_EQ(takes.made(), 2);
}

TEST(Takes, KeepsBothSidesOfAStereoSound) {
  const Take take =
      nanommo::Pack({.left = {0.5f, 1.0f}, .right = {-1.0f, 0.0f}});

  EXPECT_EQ(take->channels, 2u);
  EXPECT_EQ(take->frames(), 2u);
  EXPECT_EQ(take->samples, (std::vector<int16_t>{16384, -32767, 32767, 0}));
}
