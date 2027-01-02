#include "client/platform/key_table.h"

#include <cstddef>
#include <optional>
#include <set>
#include <string>

#include <raylib.h>
#include "gtest/gtest.h"

namespace {

using nanommo::Action;
using nanommo::KeyTable;

Action At(std::size_t index) { return static_cast<Action>(index); }

std::set<int> KeysOf(const KeyTable& table) {
  std::set<int> keys;
  for (std::size_t i = 0; i < nanommo::kActions; ++i) {
    keys.insert(table.Of(At(i)));
  }
  return keys;
}

TEST(KeyTable, HasOneKeyForEachActionAndOneActionForEachKey) {
  const KeyTable usual;
  EXPECT_EQ(KeysOf(usual).size(), nanommo::kActions);
  for (std::size_t i = 0; i < nanommo::kActions; ++i) {
    EXPECT_TRUE(KeyTable::MayHave(usual.Of(At(i)))) << i;
    EXPECT_EQ(usual.ActionOf(usual.Of(At(i))), At(i));
  }
}

TEST(KeyTable, SwapsWithTheActionThatHadTheKey) {
  KeyTable keys;
  EXPECT_TRUE(keys.Give(Action::kBag, KEY_U));
  EXPECT_EQ(keys.Of(Action::kBag), KEY_U);
  EXPECT_EQ(keys.ActionOf(KEY_I), std::nullopt);

  EXPECT_TRUE(keys.Give(Action::kBag, KEY_M));
  EXPECT_EQ(keys.Of(Action::kBag), KEY_M);
  EXPECT_EQ(keys.Of(Action::kMap), KEY_U);
  EXPECT_EQ(KeysOf(keys).size(), nanommo::kActions);
}

TEST(KeyTable, KeepsAKeyThatItIsGivenAgain) {
  KeyTable keys;
  EXPECT_TRUE(keys.Give(Action::kMap, KEY_M));
  EXPECT_EQ(keys, KeyTable());
}

TEST(KeyTable, RefusesTheKeysOfTheGame) {
  KeyTable keys;
  for (const int key : {KEY_NULL, KEY_ESCAPE, KEY_ENTER, KEY_TAB, KEY_F11,
                        KEY_LEFT_CONTROL, KEY_RIGHT_SUPER}) {
    EXPECT_FALSE(keys.Give(Action::kJump, key)) << key;
  }
  EXPECT_EQ(keys, KeyTable());
}

TEST(KeyTable, TakesBothShiftsForOne) {
  KeyTable keys;
  EXPECT_EQ(keys.ActionOf(KEY_RIGHT_SHIFT), Action::kRun);
  EXPECT_TRUE(keys.Give(Action::kJump, KEY_RIGHT_SHIFT));
  EXPECT_EQ(keys.Of(Action::kJump), KEY_LEFT_SHIFT);
  EXPECT_EQ(keys.Of(Action::kRun), KEY_SPACE);
}

TEST(KeyTable, NamesEachActionOnce) {
  std::set<std::string> codes;
  for (std::size_t i = 0; i < nanommo::kActions; ++i) {
    codes.emplace(nanommo::CodeOf(At(i)));
    EXPECT_EQ(nanommo::ActionNamed(nanommo::CodeOf(At(i))), At(i));
  }
  EXPECT_EQ(codes.size(), nanommo::kActions);
  EXPECT_EQ(nanommo::ActionNamed("fly"), std::nullopt);
}

}  // namespace
