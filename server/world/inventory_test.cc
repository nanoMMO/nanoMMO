#include "server/world/inventory.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/items.h"
#include "server/testing/test_content.h"

namespace {
constexpr uint32_t kSword = 1;
constexpr uint32_t kPotion = 2;
constexpr uint32_t kBone = 3;
constexpr uint32_t kCap = 4;
constexpr uint32_t kBlade = 5;

nanommo::items::Stack Of(uint32_t item, uint32_t count = 1) {
  nanommo::items::Stack stack;
  stack.set_item(item);
  stack.set_count(count);
  return stack;
}

std::pair<uint32_t, uint32_t> Holds(const nanommo::Inventory& inventory,
                                    const nanommo::protocol::Place& place) {
  const nanommo::items::Stack* stack = inventory.At(place);
  return stack != nullptr ? std::pair(stack->item(), stack->count())
                          : std::pair(0u, 0u);
}

constexpr uint32_t kGreatsword = 6;
constexpr uint32_t kShield = 7;
const nanommo::protocol::Place kMain =
    nanommo::Worn(nanommo::items::SLOT_MAIN_HAND);
const nanommo::protocol::Place kOff =
    nanommo::Worn(nanommo::items::SLOT_OFF_HAND);

nanommo::ItemTable Arms() {
  return *nanommo::ParseItems(R"pb(
    items {
      id: 1
      name: "Sword"
      weapon { damage: 15 }
      equip { slot: SLOT_MAIN_HAND }
    }
    items { id: 3 name: "Bone" }
    items {
      id: 6
      name: "Greatsword"
      weapon { damage: 30 }
      equip { slot: SLOT_MAIN_HAND two_handed: true }
      look { length: 2 second_grip: 0.1 }
    }
    items {
      id: 7
      name: "Shield"
      equip { slot: SLOT_OFF_HAND }
    }
  )pb");
}

void Fill(nanommo::Inventory& inventory, const nanommo::ItemTable& table) {
  while (inventory.Add(table, Of(kBone)) == 0) {
  }
}

std::map<uint32_t, uint32_t> Counts(const nanommo::Inventory& inventory) {
  std::map<uint32_t, uint32_t> counts;
  for (const auto& [slot, stack] : inventory.items().bag()) {
    counts[stack.item()] += stack.count();
  }
  for (const auto& [slot, stack] : inventory.items().worn()) {
    counts[stack.item()] += stack.count();
  }
  return counts;
}

}  // namespace

TEST(Inventory, PicksThePotionThatSuitsTheMissingHealth) {
  constexpr uint32_t kMinor = 1;
  constexpr uint32_t kHealth = 2;
  constexpr uint32_t kGreater = 3;
  const nanommo::ItemTable table = *nanommo::ParseItems(R"pb(
    items {
      id: 1
      name: "Minor"
      use { heal: 20 }
    }
    items {
      id: 2
      name: "Health"
      use { heal: 40 }
    }
    items {
      id: 3
      name: "Greater"
      use { heal: 100 }
    }
    items { id: 4 name: "Bone" }
  )pb");
  nanommo::Inventory bag;
  for (const uint32_t item : {4u, kGreater, kMinor, kHealth}) {
    ASSERT_EQ(bag.Add(table, Of(item)), 0u);
  }
  const auto potion = [&](int missing, uint32_t cooling = 0) {
    const std::optional<uint32_t> slot = nanommo::PotionFor(
        table, bag.items(), missing,
        [cooling](uint32_t, uint32_t item) { return item != cooling; });
    return slot ? bag.At(nanommo::InBag(*slot))->item() : 0u;
  };

  EXPECT_EQ(potion(5), kMinor);
  EXPECT_EQ(potion(20), kMinor);
  EXPECT_EQ(potion(35), kHealth);
  EXPECT_EQ(potion(90), kGreater);
  EXPECT_EQ(potion(300), kGreater);
  EXPECT_EQ(potion(300, kGreater), kHealth);
  EXPECT_EQ(potion(35, kHealth), kGreater);
  EXPECT_FALSE(nanommo::PotionFor(table, {}, 50, [](uint32_t, uint32_t) {
                 return true;
               }).has_value());
}

TEST(Inventory, AddsOntoStacksThenIntoEmptySlots) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;

  EXPECT_EQ(inventory.Add(gear, Of(kBone, 30)), 0u);
  EXPECT_EQ(inventory.Add(gear, Of(kPotion, 3)), 0u);
  EXPECT_EQ(inventory.Add(gear, Of(kBone, 25)), 0u);

  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(kBone, 50u));
  EXPECT_EQ(Holds(inventory, nanommo::InBag(1)), std::pair(kPotion, 3u));
  EXPECT_EQ(Holds(inventory, nanommo::InBag(2)), std::pair(kBone, 5u));
}

TEST(Inventory, SaysHowManyDidntFit) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;
  for (uint32_t slot = 0; slot < nanommo::Inventory::kBagSlots - 1; ++slot) {
    ASSERT_EQ(inventory.Add(gear, Of(kCap)), 0u);
  }
  ASSERT_EQ(inventory.Add(gear, Of(kBone, 45)), 0u);

  EXPECT_EQ(inventory.Add(gear, Of(kBone, 8)), 3u);
  EXPECT_EQ(inventory.Add(gear, Of(kCap)), 1u);
  EXPECT_EQ(inventory.Add(gear, Of(99, 2)), 2u);
  EXPECT_EQ(Counts(inventory).at(kBone), 50u);
}

TEST(Inventory, SplitsAndMergesStacks) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;
  inventory.Add(gear, Of(kBone, 30));

  EXPECT_TRUE(
      inventory.Move(gear, nanommo::InBag(0), nanommo::InBag(5), 10).ok());
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(kBone, 20u));
  EXPECT_EQ(Holds(inventory, nanommo::InBag(5)), std::pair(kBone, 10u));

  EXPECT_TRUE(inventory.Move(gear, nanommo::InBag(5), nanommo::InBag(0)).ok());
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(kBone, 30u));
  EXPECT_EQ(Holds(inventory, nanommo::InBag(5)), std::pair(0u, 0u));

  inventory.Add(gear, Of(kBone, 50));
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(kBone, 50u));
  EXPECT_EQ(Holds(inventory, nanommo::InBag(1)), std::pair(kBone, 30u));
  EXPECT_EQ(
      inventory.Move(gear, nanommo::InBag(1), nanommo::InBag(0)).message(),
      "That stack is full.");
}

TEST(Inventory, WearsWhatsWornInItsSlot) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;
  inventory.Add(gear, Of(kCap));
  inventory.Add(gear, Of(kBone, 4));

  EXPECT_EQ(inventory
                .Move(gear, nanommo::InBag(0),
                      nanommo::Worn(nanommo::items::SLOT_MAIN_HAND))
                .message(),
            "The Cap goes in the head slot.");
  EXPECT_EQ(inventory
                .Move(gear, nanommo::InBag(1),
                      nanommo::Worn(nanommo::items::SLOT_HEAD))
                .message(),
            "You can't wear the Bone.");
  EXPECT_TRUE(inventory
                  .Move(gear, nanommo::InBag(0),
                        nanommo::Worn(nanommo::items::SLOT_HEAD))
                  .ok());
  EXPECT_EQ(Holds(inventory, nanommo::Worn(nanommo::items::SLOT_HEAD)),
            std::pair(kCap, 1u));

  EXPECT_EQ(inventory
                .Move(gear, nanommo::Worn(nanommo::items::SLOT_HEAD),
                      nanommo::InBag(1))
                .message(),
            "You can't wear the Bone.");
  EXPECT_TRUE(inventory
                  .Move(gear, nanommo::Worn(nanommo::items::SLOT_HEAD),
                        nanommo::InBag(7))
                  .ok());
  EXPECT_EQ(Holds(inventory, nanommo::InBag(7)), std::pair(kCap, 1u));
}

TEST(Inventory, SwapsWhatsWornForWhatsInTheBag) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;
  ASSERT_TRUE(inventory.Wear(gear, Of(kSword)));
  EXPECT_FALSE(inventory.Wear(gear, Of(kBlade)));
  EXPECT_FALSE(inventory.Wear(gear, Of(kBone)));
  inventory.Add(gear, Of(kBlade));

  const nanommo::protocol::Place hand =
      nanommo::Worn(nanommo::items::SLOT_MAIN_HAND);
  EXPECT_TRUE(inventory.Move(gear, nanommo::InBag(0), hand).ok());
  EXPECT_EQ(Holds(inventory, hand), std::pair(kBlade, 1u));
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(kSword, 1u));

  inventory.Add(gear, Of(kBone, 10));
  inventory.Add(gear, Of(kPotion, 2));
  EXPECT_EQ(
      inventory.Move(gear, nanommo::InBag(1), nanommo::InBag(2), 4).message(),
      "Only a whole stack can swap places.");
  EXPECT_TRUE(inventory.Move(gear, nanommo::InBag(1), nanommo::InBag(2)).ok());
  EXPECT_EQ(Holds(inventory, nanommo::InBag(1)), std::pair(kPotion, 2u));
  EXPECT_EQ(Holds(inventory, nanommo::InBag(2)), std::pair(kBone, 10u));
}

TEST(Inventory, ATwoHandedWeaponAndTheOffHandSendEachOtherToTheBag) {
  const nanommo::ItemTable arms = Arms();
  nanommo::Inventory inventory;
  ASSERT_TRUE(inventory.Wear(arms, Of(kSword)));
  ASSERT_TRUE(inventory.Wear(arms, Of(kShield)));
  inventory.Add(arms, Of(kGreatsword));

  ASSERT_TRUE(inventory.Move(arms, nanommo::InBag(0), kMain).ok());
  EXPECT_EQ(Holds(inventory, kMain).first, kGreatsword);
  EXPECT_EQ(inventory.At(kOff), nullptr);
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)).first, kSword);
  EXPECT_EQ(Holds(inventory, nanommo::InBag(1)).first, kShield);

  ASSERT_TRUE(inventory.Move(arms, nanommo::InBag(1), kOff).ok());
  EXPECT_EQ(Holds(inventory, kOff).first, kShield);
  EXPECT_EQ(inventory.At(kMain), nullptr);
  EXPECT_EQ(Holds(inventory, nanommo::InBag(1)).first, kGreatsword);

  ASSERT_TRUE(inventory.Move(arms, nanommo::InBag(0), kMain).ok());
  ASSERT_TRUE(inventory.Move(arms, kMain, nanommo::InBag(1)).ok());
  EXPECT_EQ(Holds(inventory, kMain).first, kGreatsword);
  EXPECT_EQ(inventory.At(kOff), nullptr);
  EXPECT_EQ(Counts(inventory),
            (std::map<uint32_t, uint32_t>{
                {kSword, 1}, {kGreatsword, 1}, {kShield, 1}}));
  EXPECT_EQ(inventory.Move(arms, kMain, kOff).message(),
            "The Greatsword goes in the main hand slot.");
}

TEST(Inventory, RefusesATwoHandedWeaponWithoutRoomForTheOffHand) {
  const nanommo::ItemTable arms = Arms();
  nanommo::Inventory inventory;
  ASSERT_TRUE(inventory.Wear(arms, Of(kSword)));
  ASSERT_TRUE(inventory.Wear(arms, Of(kShield)));
  inventory.Add(arms, Of(kGreatsword));
  Fill(inventory, arms);

  EXPECT_EQ(inventory.Move(arms, nanommo::InBag(0), kMain).message(),
            "There's no room in your bag for the Shield.");
  EXPECT_EQ(Holds(inventory, kMain).first, kSword);
  EXPECT_EQ(Holds(inventory, kOff).first, kShield);
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)).first, kGreatsword);

  nanommo::Inventory bare;
  ASSERT_TRUE(bare.Wear(arms, Of(kShield)));
  bare.Add(arms, Of(kGreatsword));
  Fill(bare, arms);
  ASSERT_TRUE(bare.Move(arms, nanommo::InBag(0), kMain).ok());
  EXPECT_EQ(Holds(bare, kMain).first, kGreatsword);
  EXPECT_EQ(Holds(bare, nanommo::InBag(0)).first, kShield);
}

TEST(Inventory, FreesTheOffHandOfASavedCharacter) {
  const nanommo::ItemTable arms = Arms();
  nanommo::protocol::Inventory saved;
  (*saved.mutable_worn())[nanommo::items::SLOT_MAIN_HAND] = Of(kGreatsword);
  (*saved.mutable_worn())[nanommo::items::SLOT_OFF_HAND] = Of(kShield);
  nanommo::Inventory inventory(saved);
  inventory.FreeOffHand(arms);
  EXPECT_EQ(Holds(inventory, kMain).first, kGreatsword);
  EXPECT_EQ(inventory.At(kOff), nullptr);
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)).first, kShield);

  (*saved.mutable_worn())[nanommo::items::SLOT_MAIN_HAND] = Of(kSword);
  nanommo::Inventory armed(saved);
  armed.FreeOffHand(arms);
  EXPECT_EQ(Holds(armed, kOff).first, kShield);
}

TEST(Inventory, RefusesPlacesThatArentThere) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;
  inventory.Add(gear, Of(kBone));

  EXPECT_EQ(inventory
                .Move(gear, nanommo::InBag(0),
                      nanommo::InBag(nanommo::Inventory::kBagSlots))
                .message(),
            "There's no such place.");
  EXPECT_EQ(inventory.Move(gear, nanommo::InBag(0), {}).message(),
            "There's no such place.");
  EXPECT_EQ(
      inventory.Move(gear, nanommo::InBag(3), nanommo::InBag(4)).message(),
      "There's nothing there.");
  EXPECT_TRUE(inventory
                  .Move(gear, nanommo::InBag(0),
                        nanommo::InBag(nanommo::Inventory::kBagSlots - 1))
                  .ok());
}

TEST(Inventory, TakesOneAtATimeAndThrowsAway) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;
  inventory.Add(gear, Of(kPotion, 2));
  inventory.Add(gear, Of(kBone, 9));

  EXPECT_TRUE(inventory.TakeOne(nanommo::InBag(0)).ok());
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(kPotion, 1u));
  EXPECT_TRUE(inventory.TakeOne(nanommo::InBag(0)).ok());
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(0u, 0u));
  EXPECT_FALSE(inventory.TakeOne(nanommo::InBag(0)).ok());

  EXPECT_TRUE(inventory.Destroy(nanommo::InBag(1)).ok());
  EXPECT_TRUE(Counts(inventory).empty());
  EXPECT_FALSE(inventory.Destroy(nanommo::InBag(1)).ok());
}

TEST(Inventory, CountsEachChangeAsARevision) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;
  EXPECT_EQ(inventory.revision(), 0u);

  inventory.Add(gear, Of(kBone, 5));
  EXPECT_EQ(inventory.revision(), 1u);
  ASSERT_TRUE(inventory.Move(gear, nanommo::InBag(0), nanommo::InBag(1)).ok());
  EXPECT_EQ(inventory.revision(), 2u);

  ASSERT_FALSE(inventory.Move(gear, nanommo::InBag(0), nanommo::InBag(1)).ok());
  ASSERT_TRUE(inventory.Move(gear, nanommo::InBag(1), nanommo::InBag(1)).ok());
  inventory.Add(gear, Of(99));
  EXPECT_EQ(inventory.revision(), 2u);
}

TEST(Inventory, CarriesGoldUpToTheMost) {
  nanommo::Inventory inventory;
  EXPECT_EQ(inventory.AddGold(40), 0u);
  EXPECT_EQ(inventory.gold(), 40u);
  EXPECT_EQ(inventory.revision(), 1u);

  EXPECT_EQ(inventory.AddGold(nanommo::Inventory::kMostGold), 40u);
  EXPECT_EQ(inventory.gold(), nanommo::Inventory::kMostGold);
  EXPECT_EQ(inventory.AddGold(5), 5u);
  EXPECT_EQ(inventory.revision(), 2u);
}

TEST(Inventory, ReservedGoldCanOnlyBeSpentOnce) {
  nanommo::Inventory bag;
  bag.AddGold(70);
  EXPECT_FALSE(bag.ReserveGold(71).ok());
  ASSERT_TRUE(bag.ReserveGold(50).ok());
  EXPECT_FALSE(bag.ReserveGold(10).ok());
  EXPECT_FALSE(bag.TakeGold(21).ok());
  EXPECT_TRUE(bag.TakeGold(20).ok());
  bag.SettleGold(false);
  EXPECT_EQ(bag.gold(), 50u);
  ASSERT_TRUE(bag.ReserveGold(50).ok());
  bag.SettleGold(true);
  EXPECT_EQ(bag.gold(), 0u);
  EXPECT_EQ(bag.revision(), 3u);
}

TEST(Inventory, TakesAPayoutOnceAndWhenThereIsRoomForAllOfIt) {
  nanommo::Inventory bag;
  bag.AddGold(nanommo::Inventory::kMostGold - 10);
  EXPECT_FALSE(bag.TakePayout(7, 11));
  EXPECT_EQ(bag.gold(), nanommo::Inventory::kMostGold - 10);
  EXPECT_EQ(bag.items().bank_moves_size(), 0);
  EXPECT_TRUE(bag.TakePayout(7, 10));
  EXPECT_EQ(bag.gold(), nanommo::Inventory::kMostGold);
  const uint32_t revision = bag.revision();
  EXPECT_TRUE(bag.TakePayout(7, 10));
  EXPECT_EQ(bag.revision(), revision);
  bag.Settle({7, 8});
  EXPECT_EQ(bag.items().bank_moves_size(), 0);
  EXPECT_EQ(bag.gold(), nanommo::Inventory::kMostGold);
}

TEST(Inventory, HoldsAFewDepositsUntilTheyAreSettled) {
  nanommo::Inventory bag;
  bag.AddGold(100);
  for (int each = 0; each < nanommo::Inventory::kMostBankMoves; ++each) {
    EXPECT_TRUE(bag.PutInBank(3, 1).ok());
  }
  EXPECT_FALSE(bag.PutInBank(3, 1).ok());
  EXPECT_EQ(bag.gold(), 80u);
  bag.Settle({bag.items().bank_moves(0).id()});
  EXPECT_TRUE(bag.PutInBank(3, 1).ok());
}

TEST(Inventory, TakesSomeOffAStackAndGoldAway) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::Inventory inventory;
  inventory.Add(gear, Of(kBone, 9));
  inventory.AddGold(30);

  EXPECT_TRUE(inventory.Take(nanommo::InBag(0), 4).ok());
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(kBone, 5u));
  EXPECT_EQ(inventory.Take(nanommo::InBag(0), 6).message(),
            "There aren't that many there.");
  EXPECT_TRUE(inventory.Take(nanommo::InBag(0), 5).ok());
  EXPECT_EQ(Holds(inventory, nanommo::InBag(0)), std::pair(0u, 0u));

  EXPECT_TRUE(inventory.TakeGold(20).ok());
  EXPECT_EQ(inventory.TakeGold(11).message(), "You haven't that many aurei.");
  EXPECT_EQ(inventory.gold(), 10u);
}

TEST(Inventory, KeepsItemsTheContentDoesntHave) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  nanommo::protocol::Inventory saved;
  (*saved.mutable_bag())[0] = Of(99);
  saved.set_revision(4);
  nanommo::Inventory inventory(saved);

  EXPECT_TRUE(inventory.Move(gear, nanommo::InBag(0), nanommo::InBag(1)).ok());
  EXPECT_EQ(inventory
                .Move(gear, nanommo::InBag(1),
                      nanommo::Worn(nanommo::items::SLOT_HEAD))
                .message(),
            "You can't wear that.");
  EXPECT_EQ(Holds(inventory, nanommo::InBag(1)), std::pair(99u, 1u));
  EXPECT_EQ(inventory.revision(), 5u);
}

TEST(Inventory, NeverMakesOrLosesItemsAsTheyMove) {
  const nanommo::ItemTable gear = nanommo::testing::Gear();
  std::mt19937 random(7);
  const auto any_place = [&random] {
    if (std::bernoulli_distribution(0.2)(random)) {
      return nanommo::Worn(static_cast<nanommo::items::Slot>(
          std::uniform_int_distribution(0, 6)(random)));
    }
    return nanommo::InBag(std::uniform_int_distribution(
        0u, nanommo::Inventory::kBagSlots)(random));
  };
  const auto any_stack = [&random,
                          &any_place](const nanommo::Inventory& inventory) {
    std::vector<uint32_t> bag;
    for (const auto& [slot, stack] : inventory.items().bag()) {
      bag.push_back(slot);
    }
    std::vector<uint32_t> worn;
    for (const auto& [slot, stack] : inventory.items().worn()) {
      worn.push_back(slot);
    }
    std::ranges::sort(bag);
    std::ranges::sort(worn);
    std::vector<nanommo::protocol::Place> full;
    for (const uint32_t slot : bag) {
      full.push_back(nanommo::InBag(slot));
    }
    for (const uint32_t slot : worn) {
      full.push_back(nanommo::Worn(static_cast<nanommo::items::Slot>(slot)));
    }
    if (full.empty() || std::bernoulli_distribution(0.1)(random)) {
      return any_place();
    }
    return full[std::uniform_int_distribution<std::size_t>(
        0, full.size() - 1)(random)];
  };
  const auto stacks = [](const nanommo::Inventory& inventory) {
    return inventory.items().bag_size() + inventory.items().worn_size();
  };
  nanommo::Inventory inventory;
  std::map<uint32_t, uint32_t> expected;
  int splits = 0;
  int merges = 0;
  bool wore = false;
  for (int step = 0; step < 20000; ++step) {
    if (step % 20 == 0) {
      const uint32_t item = std::uniform_int_distribution(1u, 5u)(random);
      const uint32_t most =
          nanommo::StackSize(gear.by_id.at(item)) > 1 ? 60 : 1;
      const uint32_t count = std::uniform_int_distribution(1u, most)(random);
      const uint32_t left = inventory.Add(gear, Of(item, count));
      ASSERT_LE(left, count);
      if (count > left) {
        expected[item] += count - left;
      }
    }
    if (step % 15 == 0) {
      const nanommo::protocol::Place place = any_stack(inventory);
      if (const nanommo::items::Stack* stack = inventory.At(place)) {
        const uint32_t item = stack->item();
        expected[item] -= stack->count();
        if (expected[item] == 0) {
          expected.erase(item);
        }
        ASSERT_TRUE(inventory.Destroy(place).ok());
      }
    }
    const uint32_t before = inventory.revision();
    const int stacks_before = stacks(inventory);
    const bool moved = inventory
                           .Move(gear, any_stack(inventory), any_place(),
                                 std::uniform_int_distribution(0u, 20u)(random))
                           .ok();
    ASSERT_GE(inventory.revision(), before);
    ASSERT_TRUE(moved || inventory.revision() == before);
    splits += stacks(inventory) > stacks_before;
    merges += stacks(inventory) < stacks_before;

    ASSERT_EQ(Counts(inventory), expected) << "at step " << step;
    for (const auto& [slot, stack] : inventory.items().bag()) {
      ASSERT_LT(slot, nanommo::Inventory::kBagSlots);
      ASSERT_GE(stack.count(), 1u);
      ASSERT_LE(stack.count(), nanommo::StackSize(gear.by_id.at(stack.item())));
    }
    for (const auto& [slot, stack] : inventory.items().worn()) {
      ASSERT_EQ(stack.count(), 1u);
      ASSERT_TRUE(nanommo::GoesIn(gear.by_id.at(stack.item()),
                                  static_cast<nanommo::items::Slot>(slot)));
      wore = true;
    }
  }
  EXPECT_GT(splits, 100);
  EXPECT_GT(merges, 50);
  EXPECT_TRUE(wore);
}
