#include "server/world/drops.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "gtest/gtest.h"

namespace {
using std::chrono::seconds;

nanommo::Dropped Blade(uint32_t unsaved = 0) {
  nanommo::Dropped dropped{.expires = seconds(10), .unsaved = unsaved};
  dropped.stack.set_item(1);
  return dropped;
}
}  // namespace

TEST(Drops, TheOldestMakesRoomForTheNewest) {
  nanommo::Drops drops;
  const uint32_t first = drops.Add(Blade());
  const uint32_t second = drops.Add(Blade());
  for (std::size_t i = 2; i < nanommo::Drops::kMost; ++i) {
    drops.Add(Blade());
  }
  EXPECT_NE(drops.Find(first), nullptr);

  const uint32_t last = drops.Add(Blade());
  EXPECT_EQ(drops.all().size(), nanommo::Drops::kMost);
  EXPECT_EQ(drops.Find(first), nullptr);
  EXPECT_NE(drops.Find(second), nullptr);
  EXPECT_NE(drops.Find(last), nullptr);
}

TEST(Drops, ExpireOnTime) {
  nanommo::Drops drops;
  const uint32_t blade = drops.Add(Blade());
  drops.Step(seconds(10) - std::chrono::milliseconds(50));
  EXPECT_NE(drops.Find(blade), nullptr);
  drops.Step(seconds(10));
  EXPECT_EQ(drops.Find(blade), nullptr);
}

TEST(Drops, OnesOfABagThatWasSavedStayAndOthersGo) {
  nanommo::Drops drops;
  const uint32_t alices = drops.Add(Blade(1));
  const uint32_t marias = drops.Add(Blade(2));
  const uint32_t monsters = drops.Add(Blade());
  drops.Saved(1);
  ASSERT_NE(drops.Find(alices), nullptr);
  EXPECT_EQ(drops.Find(alices)->unsaved, 0u);
  EXPECT_EQ(drops.Find(marias)->unsaved, 2u);

  drops.Lost(1);
  drops.Lost(2);
  EXPECT_NE(drops.Find(alices), nullptr);
  EXPECT_EQ(drops.Find(marias), nullptr);
  EXPECT_NE(drops.Find(monsters), nullptr);
}

TEST(Drops, SayTheLastChangeOfEach) {
  nanommo::Drops drops;
  const uint32_t blade = drops.Add(Blade());
  const uint32_t other = drops.Add(Blade());
  drops.Leave(blade, 2);
  drops.Take(blade, 7);
  const std::vector<nanommo::DropChange> changes = drops.TakeChanges();
  ASSERT_EQ(changes.size(), 2u);
  EXPECT_EQ(changes[0].id, blade);
  EXPECT_EQ(changes[0].taker, 7u);
  EXPECT_EQ(changes[1].id, other);
  EXPECT_EQ(changes[1].taker, 0u);
  EXPECT_TRUE(drops.TakeChanges().empty());
}
