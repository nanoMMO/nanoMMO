#include "client/i18n/thai.h"

#include "gtest/gtest.h"

namespace {

using nanommo::StackThai;

TEST(StackThai, LeavesOtherTextAlone) {
  EXPECT_EQ(StackThai(""), "");
  EXPECT_EQ(StackThai("Setări, $0 aurei"), "Setări, $0 aurei");
  EXPECT_EQ(StackThai("ภาษาไทย"), "ภาษาไทย");
  EXPECT_EQ(StackThai("ไม่"), "ไม่");
  EXPECT_EQ(StackThai("\xE0\xB8"), "\xE0\xB8");
}

TEST(StackThai, RaisesAToneOverAVowel) {
  EXPECT_EQ(StackThai("ตั้งค่า"), "ตั\u0E5Dงค่า");
  EXPECT_EQ(StackThai("ที่นี่"), "ที\u0E5Cนี\u0E5C");
  // The vowel is below, which leaves the tone at the usual height.
  EXPECT_EQ(StackThai("ผู้"), "ผู้");
}

TEST(StackThai, MovesMarksOffATallStem) {
  EXPECT_EQ(StackThai("ฟ้า"), "ฟ\u0E62า");
  EXPECT_EQ(StackThai("ปุ่ม"), "ปุ\u0E61ม");
  EXPECT_EQ(StackThai("ปิด"), "ป\u0E6Cด");
  EXPECT_EQ(StackThai("ปี่"), "ป\u0E6D\u0E66");
  // The stem of the consonant before doesn't count.
  EXPECT_EQ(StackThai("ปที่"), "ปที\u0E5C");
}

TEST(StackThai, SplitsSaraAmUnderATone) {
  EXPECT_EQ(StackThai("น้ำ"), "น\u0E4D\u0E5Dา");
  EXPECT_EQ(StackThai("ป้ำ"), "ป\u0E71\u0E67า");
  EXPECT_EQ(StackThai("ทำ"), "ทำ");
}

TEST(StackThai, CutsTheTailOverAVowelBelow) {
  EXPECT_EQ(StackThai("กตัญญู"), "กตัญ\u0E72ู");
  EXPECT_EQ(StackThai("ฐาน"), "ฐาน");
}

}  // namespace
