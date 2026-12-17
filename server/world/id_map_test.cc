#include "server/world/id_map.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "gtest/gtest.h"

namespace nanommo {
namespace {

std::vector<uint32_t> IdsOf(const IdMap<std::string>& units) {
  std::vector<uint32_t> ids;
  for (const auto& [id, unit] : units) {
    ids.push_back(id);
  }
  return ids;
}

TEST(IdMap, WalksItsUnitsInTheOrderOfTheirIds) {
  IdMap<std::string> units;
  units.insert_or_assign(7, "seven");
  units.insert_or_assign(2, "two");
  units[9] = "nine";
  units.try_emplace(4, "four");
  EXPECT_EQ(IdsOf(units), (std::vector<uint32_t>{2, 4, 7, 9}));
  EXPECT_EQ(units.at(7), "seven");
  EXPECT_EQ(units.size(), 4U);
}

TEST(IdMap, FindsAUnitByItsIdAndTellsWhenThereIsNone) {
  IdMap<std::string> units;
  units.insert_or_assign(3, "three");
  EXPECT_TRUE(units.contains(3));
  EXPECT_EQ(units.count(4), 0U);
  EXPECT_EQ(units.find(4), units.end());
  EXPECT_EQ(units.find(3)->second, "three");
  EXPECT_THROW(units.at(4), std::out_of_range);
}

TEST(IdMap, PutsAUnitInPlaceOfOneWithTheSameId) {
  IdMap<std::string> units;
  EXPECT_TRUE(units.insert_or_assign(5, "old").second);
  EXPECT_FALSE(units.insert_or_assign(5, "new").second);
  EXPECT_FALSE(units.try_emplace(5, "kept out").second);
  EXPECT_EQ(units.at(5), "new");
  EXPECT_EQ(units.size(), 1U);

  // From a list, as a std::map, in any order, and the first of an id stays.
  const IdMap<std::string> listed = {{3, "three"}, {1, "one"}, {3, "again"}};
  EXPECT_EQ(IdsOf(listed), (std::vector<uint32_t>{1, 3}));
  EXPECT_EQ(listed.at(3), "three");
}

TEST(IdMap, KeepsTheOthersInOrderAsUnitsGo) {
  IdMap<std::string> units;
  for (uint32_t id = 1; id <= 6; ++id) {
    units.insert_or_assign(id, std::to_string(id));
  }
  EXPECT_EQ(units.erase(3), 1U);
  EXPECT_EQ(units.erase(3), 0U);
  units.erase(units.find(1));
  EXPECT_EQ(IdsOf(units), (std::vector<uint32_t>{2, 4, 5, 6}));
  EXPECT_EQ(units.at(5), "5");
}

TEST(IdMap, ErasesWithATestThatSeesAllUnitsAsTheyWere) {
  // By whom each was called, as an add goes once its boss has gone.
  IdMap<uint32_t> called_by;
  called_by.insert_or_assign(1, 0);
  called_by.insert_or_assign(2, 1);
  called_by.insert_or_assign(4, 9);
  called_by.insert_or_assign(5, 4);
  const std::size_t gone = called_by.EraseIf([&](const auto& entry) {
    return entry.second != 0 && !called_by.contains(entry.second);
  });
  // 4's boss was never there, while 5 still finds 4, which goes in the same
  // pass.
  EXPECT_EQ(gone, 1U);
  std::vector<uint32_t> ids;
  for (const auto& [id, boss] : called_by) {
    ids.push_back(id);
  }
  EXPECT_EQ(ids, (std::vector<uint32_t>{1, 2, 5}));
}

}  // namespace
}  // namespace nanommo
