#include "common/terrain/coordinate.h"

#include <cstdint>
#include <limits>
#include <sstream>

#include "gtest/gtest.h"

namespace nanommo {
namespace {

TEST(Coordinate, KeepsMetresToTheNearestMillimetre) {
  EXPECT_EQ(Coordinate(2.5f).millimetres(), 2500);
  EXPECT_EQ(Coordinate(-0.0004f).millimetres(), 0);
  EXPECT_EQ(Coordinate(0.0005f).millimetres(), 1);
  EXPECT_EQ(Coordinate(-0.0005f).millimetres(), -1);
  EXPECT_EQ(Coordinate(0.1f).millimetres(), 100);
  EXPECT_FLOAT_EQ(Coordinate(12.345f).metres(), 12.345f);
}

TEST(Coordinate, GoesToTheNearestCentimetreWithHalvesAwayFromZero) {
  EXPECT_EQ(Coordinate::FromMillimetres(1234).centimetres(), 123);
  EXPECT_EQ(Coordinate::FromMillimetres(1235).centimetres(), 124);
  EXPECT_EQ(Coordinate::FromMillimetres(-1235).centimetres(), -124);
  EXPECT_EQ(Coordinate::FromMillimetres(-1234).centimetres(), -123);
  EXPECT_EQ(Coordinate::FromCentimetres(-124).millimetres(), -1240);
}

TEST(Coordinate, SaysHowFarApartTwoAreFromTheirMillimetres) {
  // 2,000 km out, where a float in metres has steps of 12.5 cm.
  const Coordinate distant = Coordinate::FromMillimetres(2'000'000'000);
  const Coordinate next = Coordinate::FromMillimetres(2'000'000'037);
  EXPECT_FLOAT_EQ(next - distant, 0.037f);
  EXPECT_FLOAT_EQ(distant - next, -0.037f);
  // Both ends of the range, apart, which takes more than 32 bits.
  const Coordinate east =
      Coordinate::FromMillimetres(std::numeric_limits<int32_t>::max());
  const Coordinate west =
      Coordinate::FromMillimetres(std::numeric_limits<int32_t>::min());
  EXPECT_NEAR(east - west, 4'294'967.295f, 1.0f);
}

TEST(Coordinate, MovesByMetresToTheNearestMillimetre) {
  Coordinate x = Coordinate::FromMillimetres(2'000'000'000);
  x += 0.0904f;
  EXPECT_EQ(x.millimetres(), 2'000'000'090);
  x -= 0.0904f;
  EXPECT_EQ(x.millimetres(), 2'000'000'000);
  EXPECT_EQ((x + 1.0f).millimetres(), 2'000'001'000);
  EXPECT_EQ((-1.0f + x).millimetres(), 1'999'999'000);
}

TEST(Coordinate, HoldsWithinItsRangeAndTakesNotANumberAsZero) {
  EXPECT_EQ(Coordinate(1.0e12f).millimetres(),
            std::numeric_limits<int32_t>::max());
  EXPECT_EQ(Coordinate(-1.0e12f).millimetres(),
            std::numeric_limits<int32_t>::min());
  EXPECT_EQ(Coordinate(std::numeric_limits<float>::quiet_NaN()).millimetres(),
            0);
}

TEST(Coordinate, ComparesAndPrintsInMetres) {
  EXPECT_LT(Coordinate(-1.0f), Coordinate(0.5f));
  EXPECT_EQ(Coordinate(0.5f), Coordinate::FromMillimetres(500));
  std::ostringstream printed;
  printed << Coordinate(-12.045f) << ", " << Coordinate(3.0f);
  EXPECT_EQ(printed.str(), "-12.045 m, 3.000 m");
}

}  // namespace
}  // namespace nanommo
