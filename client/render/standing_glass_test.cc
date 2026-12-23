#include "client/render/standing_glass.h"

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/render/wires.h"

namespace {

using nanommo::StandingGlass;
using nanommo::WireLook;
using nanommo::Wires;

constexpr float kStep = 0.05f;
constexpr Vector2 kHere{0.0f, 0.0f};

void Pass(StandingGlass& glass, Wires& wires, float seconds, WireLook own) {
  for (float t = 0.0f; t < seconds; t += kStep) {
    wires.Update(kStep);
    glass.Update(kStep, own, kHere, wires);
  }
}

TEST(StandingGlass, ShowsTheWiresForTenSeconds) {
  StandingGlass glass;
  Wires wires;
  Pass(glass, wires, 1.0f, WireLook::kPicture);
  EXPECT_EQ(wires.look(), WireLook::kPicture);

  glass.Touch(2, {30.0f, 40.0f});
  Pass(glass, wires, 9.0f, WireLook::kPicture);
  EXPECT_EQ(wires.look(), WireLook::kOver);
  EXPECT_FALSE(wires.reach().has_value());
  EXPECT_EQ(glass.terminal(), 2);
  EXPECT_FLOAT_EQ(glass.lit(), 1.0f);

  Pass(glass, wires, 1.5f, WireLook::kPicture);
  EXPECT_EQ(wires.look(), WireLook::kPicture);
  ASSERT_TRUE(wires.reach().has_value());
  EXPECT_FALSE(glass.idle());

  Pass(glass, wires, 5.0f, WireLook::kPicture);
  EXPECT_FALSE(wires.reach().has_value());
  EXPECT_TRUE(glass.idle());
  EXPECT_FLOAT_EQ(glass.lit(), 0.0f);
}

TEST(StandingGlass, CanBeUsedAgainOnceTheWaveIsBack) {
  StandingGlass glass;
  Wires wires;
  glass.Touch(0, kHere);
  Pass(glass, wires, 5.0f, WireLook::kPicture);
  glass.Touch(1, kHere);
  EXPECT_EQ(glass.terminal(), 0);
  Pass(glass, wires, 10.0f, WireLook::kPicture);
  ASSERT_TRUE(glass.idle());

  glass.Touch(1, kHere);
  Pass(glass, wires, 1.0f, WireLook::kPicture);
  EXPECT_EQ(glass.terminal(), 1);
  EXPECT_EQ(wires.look(), WireLook::kOver);
}

TEST(StandingGlass, LeavesThePlayersOwnViewOn) {
  StandingGlass glass;
  Wires wires;
  Pass(glass, wires, 6.0f, WireLook::kAlone);
  glass.Touch(0, kHere);
  Pass(glass, wires, 20.0f, WireLook::kAlone);
  EXPECT_EQ(wires.look(), WireLook::kAlone);
  EXPECT_FALSE(wires.reach().has_value());
  EXPECT_TRUE(glass.idle());
}

}  // namespace
