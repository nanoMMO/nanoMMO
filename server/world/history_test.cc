#include "server/world/history.h"

#include <chrono>
#include <optional>

#include "gtest/gtest.h"

namespace nanommo {
namespace {
using std::chrono::milliseconds;

TEST(History, PlacesBetweenTwoTicks) {
  History history;
  history.Record(1, milliseconds(1000), {.x = 0.0f, .z = 2.0f});
  history.Record(1, milliseconds(1050), {.x = 1.0f, .z = 2.0f});

  const std::optional<Position> then = history.At(1, milliseconds(1010));
  ASSERT_TRUE(then.has_value());
  EXPECT_EQ(then->x, 0.2f);
  EXPECT_EQ(then->z, 2.0f);
  EXPECT_FALSE(history.At(2, milliseconds(1010)).has_value());
}

TEST(History, KeepsNothingOlderThanItsMost) {
  History history;
  for (int tick = 0; tick <= 30; ++tick) {
    history.Record(1, milliseconds(50 * tick),
                   {.x = static_cast<float>(tick), .z = 0.0f});
  }

  EXPECT_EQ(history.At(1, milliseconds(500))->x, 10.0f);
  EXPECT_EQ(history.At(1, milliseconds(0))->x, 10.0f);
  EXPECT_EQ(history.At(1, milliseconds(2000))->x, 30.0f);

  history.Leave(1);
  EXPECT_FALSE(history.At(1, milliseconds(1500)).has_value());
}

}  // namespace
}  // namespace nanommo
