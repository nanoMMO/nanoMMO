#include "client/render/wires.h"

#include "gtest/gtest.h"

TEST(Wires, TheWorldIsItsPictureUntilAskedOtherwise) {
  const nanommo::Wires wires;

  EXPECT_EQ(wires.look(), nanommo::WireLook::kPicture);
  EXPECT_FALSE(wires.reach().has_value());
}

TEST(Wires, AWaveGoesOutFasterAndFaster) {
  nanommo::Wires wires;
  wires.Turn(nanommo::WireLook::kOver, {3.0f, 4.0f});
  ASSERT_TRUE(wires.reach().has_value());
  const float first = *wires.reach();

  wires.Update(0.5f);
  const float second = *wires.reach();
  wires.Update(0.5f);
  const float third = *wires.reach();

  EXPECT_LT(first, 5.0f);
  EXPECT_GT(second, first);
  EXPECT_GT(third - second, second - first);
}

TEST(Wires, TheWaveIsGoneOnceItHasCrossedTheWorld) {
  nanommo::Wires wires;
  wires.Turn(nanommo::WireLook::kAlone, {0.0f, 0.0f});

  for (int i = 0; i < 60 && wires.reach(); ++i) {
    wires.Update(0.1f);
    if (wires.reach()) {
      EXPECT_LT(*wires.reach(), 2.0f * nanommo::Wires::kReach);
    }
  }

  EXPECT_FALSE(wires.reach().has_value());
  EXPECT_EQ(wires.look(), nanommo::WireLook::kAlone);
}

TEST(Wires, AWaveThatIsCalledBackShrinksAndLeavesThePicture) {
  nanommo::Wires wires;
  wires.Turn(nanommo::WireLook::kOver, {0.0f, 0.0f});
  wires.Update(10.0f);
  ASSERT_FALSE(wires.reach().has_value());

  wires.Recall({5.0f, 6.0f});
  ASSERT_TRUE(wires.reach().has_value());
  const float first = *wires.reach();
  EXPECT_GE(first, nanommo::Wires::kReach);
  wires.Update(1.0f);
  ASSERT_TRUE(wires.reach().has_value());
  EXPECT_LT(*wires.reach(), first);
  wires.Update(5.0f);

  EXPECT_FALSE(wires.reach().has_value());
  EXPECT_EQ(wires.look(), nanommo::WireLook::kPicture);
}

TEST(Wires, TheLookItHasAlreadySendsNoWave) {
  nanommo::Wires wires;

  wires.Turn(nanommo::WireLook::kPicture, {0.0f, 0.0f});

  EXPECT_FALSE(wires.reach().has_value());
}
