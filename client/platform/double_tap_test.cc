#include "client/platform/double_tap.h"

#include <cstddef>
#include <optional>
#include <string_view>

#include "gtest/gtest.h"

namespace {

constexpr float kFrame = 1.0f / 60.0f;

int Taps(std::string_view first, std::string_view second = "") {
  nanommo::DoubleTap taps;
  int found = 0;
  for (std::size_t frame = 0; frame < first.size(); ++frame) {
    const bool other = frame < second.size() && second[frame] == '#';
    const std::optional<int> key =
        taps.Update({first[frame] == '#', other, false, false}, kFrame);
    found += key == 0 ? 1 : 0;
    EXPECT_NE(key, 1);
  }
  return found;
}

}  // namespace

TEST(DoubleTap, TakesTwoPressesOfOneKeyInQuickSuccession) {
  EXPECT_EQ(Taps("..###....###############"), 1);
  EXPECT_EQ(Taps("..###............#######"), 0);
  EXPECT_EQ(Taps("..##############..######"), 0);
  EXPECT_EQ(Taps("..#.#.#................."), 1);
  EXPECT_EQ(Taps("..#.#.#.#..............."), 2);
}

TEST(DoubleTap, StartsOverWithAnotherKeyInBetween) {
  EXPECT_EQ(Taps("..##......##............",  //
                 ".....##................."),
            0);
  EXPECT_EQ(Taps("..##...##...............",  //
                 "########################"),
            1);
}
