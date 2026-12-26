#include "client/ui/looks/pointers.h"

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <set>
#include <vector>

#include "gtest/gtest.h"

namespace {

using nanommo::looks::DrawPointer;
using nanommo::looks::kPointers;
using nanommo::looks::Pointer;
using nanommo::looks::PointerPicture;

int AlphaAt(const PointerPicture& picture, int x, int y) {
  const int byte = 4 * (y * picture.side + x) + 3;
  return picture.rgba.at(static_cast<std::size_t>(byte));
}

TEST(PointersTest, ClickWhereTheyAreDrawn) {
  for (const int side : {32, 48, 64}) {
    for (int i = 0; i < kPointers; ++i) {
      const PointerPicture picture = DrawPointer(static_cast<Pointer>(i), side);
      ASSERT_EQ(std::ssize(picture.rgba), side * side * 4);
      EXPECT_EQ(AlphaAt(picture, picture.hot_x, picture.hot_y), 255)
          << i << " at " << side;
    }
  }
}

TEST(PointersTest, KeepTheirOutlineInsideThePicture) {
  for (int i = 0; i < kPointers; ++i) {
    const PointerPicture picture = DrawPointer(static_cast<Pointer>(i), 64);
    for (int at = 0; at < picture.side; ++at) {
      const int last = picture.side - 1;
      EXPECT_LT(AlphaAt(picture, at, 0), 255) << i;
      EXPECT_LT(AlphaAt(picture, at, last), 255) << i;
      EXPECT_LT(AlphaAt(picture, 0, at), 255) << i;
      EXPECT_LT(AlphaAt(picture, last, at), 255) << i;
    }
  }
}

TEST(PointersTest, AllDiffer) {
  std::set<std::vector<uint8_t>> seen;
  for (int i = 0; i < kPointers; ++i) {
    seen.insert(DrawPointer(static_cast<Pointer>(i), 32).rgba);
  }
  EXPECT_EQ(seen.size(), static_cast<std::size_t>(kPointers));
}

}  // namespace
