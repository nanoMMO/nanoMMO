#include "client/platform/touch.h"

#include <raylib.h>
#include <raymath.h>

#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include "client/platform/device.h"
#include "gtest/gtest.h"

namespace {

using Points = std::vector<nanommo::TouchPoint>;

// A frame at 60 a second.
constexpr float kFrame = 1.0f / 60.0f;

// A phone's screen, on its side, with the stick's zone and the buttons on it.
const nanommo::TouchControls kControls =
    nanommo::TouchControlsIn({.max = {852.0f, 393.0f}});

nanommo::Zones Zones(std::vector<nanommo::Box> windows = {}) {
  return {.windows = std::move(windows),
          .buttons = kControls.Buttons(),
          .stick = kControls.stick};
}

// A point in the stick's zone, and one in the world, in the screen's middle.
constexpr Vector2 kThumb{150.0f, 300.0f};
constexpr Vector2 kWorld{426.0f, 150.0f};

Vector2 Plus(Vector2 at, float x, float y) { return {at.x + x, at.y + y}; }

}  // namespace

TEST(Stick, DoesNothingInsideItsDeadZone) {
  // 12% of its 56 points is 6.72.
  const Vector3 still = nanommo::StickMovement(kThumb, Plus(kThumb, 6.7f, 0));
  EXPECT_EQ(still.x, 0.0f);
  EXPECT_EQ(still.z, 0.0f);
  const Vector3 walking = nanommo::StickMovement(kThumb, Plus(kThumb, 6.8f, 0));
  EXPECT_FLOAT_EQ(walking.x, 1.0f);
}

TEST(Stick, WalksTheWayItsPushedInEachOfEightDirectionsAndBetween) {
  for (int eighth = 0; eighth < 8; ++eighth) {
    const float angle =
        static_cast<float>(eighth) * std::numbers::pi_v<float> / 4.0f;
    const Vector2 pushed{30.0f * std::cos(angle), 30.0f * std::sin(angle)};
    const Vector3 way =
        nanommo::StickMovement(kThumb, Plus(kThumb, pushed.x, pushed.y));
    EXPECT_NEAR(way.x, std::cos(angle), 1e-5f) << eighth;
    EXPECT_NEAR(way.z, std::sin(angle), 1e-5f) << eighth;
    EXPECT_EQ(way.y, 0.0f);
  }
  // Up the screen is away from the camera, as W is.
  EXPECT_FLOAT_EQ(nanommo::StickMovement(kThumb, Plus(kThumb, 0, -30)).z,
                  -1.0f);
  // And at 30 degrees, between two of them, it's 30 degrees too.
  const Vector3 between = nanommo::StickMovement(kThumb, Plus(kThumb, 26, 15));
  EXPECT_NEAR(std::atan2(between.z, between.x), std::atan2(15.0f, 26.0f),
              1e-5f);
}

TEST(Stick, WalksAtFullLengthHoweverFarItsPushed) {
  for (const float push : {8.0f, 20.0f, 56.0f, 200.0f}) {
    const Vector3 way = nanommo::StickMovement(kThumb, Plus(kThumb, push, 0));
    EXPECT_FLOAT_EQ(std::hypot(way.x, way.z), 1.0f) << push;
  }
}

TEST(Stick, RunsPushedPastThreeQuartersOfItsReach) {
  // 75% of 56 points is 42.
  EXPECT_FALSE(nanommo::StickRunning(kThumb, Plus(kThumb, 0, -42.0f)));
  EXPECT_TRUE(nanommo::StickRunning(kThumb, Plus(kThumb, 0, -42.5f)));
}

TEST(Stick, ItsKnobStaysWithinItsReach) {
  const Vector2 knob = nanommo::StickKnob(kThumb, Plus(kThumb, 300, 0));
  EXPECT_FLOAT_EQ(knob.x, kThumb.x + nanommo::kStickReach);
  const Vector2 near = nanommo::StickKnob(kThumb, Plus(kThumb, 20, 0));
  EXPECT_FLOAT_EQ(near.x, kThumb.x + 20);
}

TEST(Fingers, AThumbKeepsTheStickAsItCrossesIntoTheWorld) {
  nanommo::Fingers fingers;
  fingers.Update(Points{{.id = 1, .at = kThumb}}, Zones(), kFrame);
  ASSERT_NE(fingers.Owned(nanommo::Owner::kStick), nullptr);
  fingers.Update(Points{{.id = 1, .at = kWorld}}, Zones(), kFrame);
  const nanommo::Finger* thumb = fingers.Owned(nanommo::Owner::kStick);
  ASSERT_NE(thumb, nullptr);
  EXPECT_FLOAT_EQ(thumb->at.x, kWorld.x);
  EXPECT_EQ(fingers.Owned(nanommo::Owner::kWorld), nullptr);
}

TEST(Fingers, LettingGoOfTheStickStopsIt) {
  nanommo::Fingers fingers;
  fingers.Update(Points{{.id = 1, .at = kThumb}}, Zones(), kFrame);
  fingers.Update(Points{{.id = 1, .at = Plus(kThumb, 30, 0)}}, Zones(), kFrame);
  ASSERT_NE(fingers.Owned(nanommo::Owner::kStick), nullptr);
  fingers.Update({}, Zones(), kFrame);
  EXPECT_EQ(fingers.Owned(nanommo::Owner::kStick), nullptr);
  EXPECT_TRUE(fingers.lifted());
  // Its ring stays where it was.
  ASSERT_TRUE(fingers.last_stick().has_value());
  EXPECT_FLOAT_EQ(fingers.last_stick()->x, kThumb.x);
}

TEST(Fingers, TheStickAndTheAttackButtonHeldAtOnceBothAct) {
  nanommo::Fingers fingers;
  const Vector2 attack = kControls.attack.centre;
  fingers.Update(Points{{.id = 1, .at = kThumb}, {.id = 2, .at = attack}},
                 Zones(), kFrame);
  EXPECT_NE(fingers.Owned(nanommo::Owner::kStick), nullptr);
  EXPECT_TRUE(fingers.Held(nanommo::kAttackButton));
  EXPECT_TRUE(fingers.Pressed(nanommo::kAttackButton));
  // Pressed the frame it lands, and held after.
  fingers.Update(Points{{.id = 1, .at = kThumb}, {.id = 2, .at = attack}},
                 Zones(), kFrame);
  EXPECT_FALSE(fingers.Pressed(nanommo::kAttackButton));
  EXPECT_TRUE(fingers.Held(nanommo::kAttackButton));
  EXPECT_FALSE(fingers.Held(nanommo::kPageButton));
}

TEST(Fingers, AFingerThatLandsOnAWindowIsTheWindowsAndMovesNothing) {
  nanommo::Fingers fingers;
  // A window over the stick's zone, as the open chat is.
  const nanommo::Box chat{.min = {100.0f, 250.0f}, .max = {300.0f, 350.0f}};
  fingers.Update(Points{{.id = 1, .at = kThumb}}, Zones({chat}), kFrame);
  EXPECT_NE(fingers.Owned(nanommo::Owner::kWindow), nullptr);
  EXPECT_EQ(fingers.Owned(nanommo::Owner::kStick), nullptr);
  fingers.Update(Points{{.id = 1, .at = Plus(kThumb, 40, 0)}}, Zones({chat}),
                 kFrame);
  EXPECT_EQ(fingers.drag().x, 0.0f);
  fingers.Update({}, Zones({chat}), kFrame);
  EXPECT_FALSE(fingers.tap().has_value());
}

TEST(Fingers, ATapIsToldFromATouchThatStraysOrStaysTooLong) {
  const auto lifted_after = [](float strayed, float seconds) {
    nanommo::Fingers fingers;
    fingers.Update(Points{{.id = 7, .at = kWorld}}, Zones(), 0.0f);
    fingers.Update(Points{{.id = 7, .at = Plus(kWorld, strayed, 0)}}, Zones(),
                   seconds);
    fingers.Update({}, Zones(), kFrame);
    return fingers.tap();
  };
  // 11.9 points and 0.3 s are a tap, where it landed.
  const std::optional<Vector2> tap = lifted_after(11.9f, 0.3f);
  ASSERT_TRUE(tap.has_value());
  EXPECT_FLOAT_EQ(tap->x, kWorld.x);
  // 12 points, or a moment longer, aren't.
  EXPECT_FALSE(lifted_after(12.0f, 0.3f).has_value());
  EXPECT_FALSE(lifted_after(0.0f, 0.31f).has_value());
}

TEST(Fingers, AFingerAndroidTakesForBackNeitherLiftsNorTaps) {
  // Where a swipe for Back can start, at the screen's left edge, above the
  // stick's zone.
  constexpr Vector2 kEdge{2.0f, 60.0f};
  const auto after = [&](bool taken) {
    nanommo::Fingers fingers;
    fingers.Update(Points{{.id = 7, .at = kEdge}}, Zones(), kFrame);
    if (taken) {
      fingers.Cancel();
    }
    fingers.Update({}, Zones(), kFrame);
    return fingers;
  };
  // Lifted there, it's a tap, where it landed.
  const nanommo::Fingers lifted = after(false);
  EXPECT_TRUE(lifted.lifted());
  ASSERT_TRUE(lifted.tap().has_value());
  EXPECT_FLOAT_EQ(lifted.tap()->x, kEdge.x);
  // Taken by Android, it's forgotten, and neither lifts nor taps.
  const nanommo::Fingers taken = after(true);
  EXPECT_TRUE(taken.down().empty());
  EXPECT_FALSE(taken.lifted());
  EXPECT_FALSE(taken.tap().has_value());
}

TEST(Fingers, AFingerDraggedAcrossTheWorldMovesByItsFrame) {
  nanommo::Fingers fingers;
  fingers.Update(Points{{.id = 7, .at = kWorld}}, Zones(), kFrame);
  // Under 12 points, it's still held still.
  fingers.Update(Points{{.id = 7, .at = Plus(kWorld, 10, 0)}}, Zones(), kFrame);
  EXPECT_EQ(fingers.drag().x, 0.0f);
  fingers.Update(Points{{.id = 7, .at = Plus(kWorld, 30, -4)}}, Zones(),
                 kFrame);
  EXPECT_FLOAT_EQ(fingers.drag().x, 20.0f);
  EXPECT_FLOAT_EQ(fingers.drag().y, -4.0f);
}

TEST(Fingers, TwoFingersPinchByHowMuchFartherApartTheyAre) {
  nanommo::Fingers fingers;
  fingers.Update(Points{{.id = 3, .at = Plus(kWorld, -50, 0)},
                        {.id = 4, .at = Plus(kWorld, 50, 0)}},
                 Zones(), kFrame);
  EXPECT_FLOAT_EQ(fingers.pinch(), 1.0f);
  fingers.Update(Points{{.id = 3, .at = Plus(kWorld, -75, 0)},
                        {.id = 4, .at = Plus(kWorld, 75, 0)}},
                 Zones(), kFrame);
  EXPECT_FLOAT_EQ(fingers.pinch(), 1.5f);
  // Two fingers pinch, and neither drags.
  EXPECT_EQ(fingers.drag().x, 0.0f);
}

TEST(Fingers, AFingerHeldStillOnAWindowIsALongPressOnce) {
  nanommo::Fingers fingers;
  const nanommo::Box bag{.min = {500.0f, 100.0f}, .max = {800.0f, 300.0f}};
  const Vector2 slot{600.0f, 150.0f};
  int presses = 0;
  for (int frame = 0; frame < 60; ++frame) {
    fingers.Update(Points{{.id = 5, .at = slot}}, Zones({bag}), kFrame);
    presses += fingers.long_press().has_value() ? 1 : 0;
  }
  EXPECT_EQ(presses, 1);
  // One that's moved isn't.
  nanommo::Fingers moved;
  moved.Update(Points{{.id = 5, .at = slot}}, Zones({bag}), kFrame);
  for (int frame = 0; frame < 60; ++frame) {
    moved.Update(Points{{.id = 5, .at = Plus(slot, 20, 0)}}, Zones({bag}),
                 kFrame);
    EXPECT_FALSE(moved.long_press().has_value());
  }
}

TEST(TouchControls, FitTheScreenWithDiscsAFingerCanHit) {
  const nanommo::Box screen{.max = {852.0f, 393.0f}};
  const std::vector<nanommo::Circle> buttons = kControls.Buttons();
  for (std::size_t i = 0; i < buttons.size(); ++i) {
    const nanommo::Circle& disc = buttons[i];
    // Apple's smallest is 44 points across.
    EXPECT_GE(2.0f * disc.radius, 44.0f) << i;
    EXPECT_GE(disc.centre.x - disc.radius, screen.min.x) << i;
    EXPECT_LE(disc.centre.x + disc.radius, screen.max.x) << i;
    EXPECT_LE(disc.centre.y + disc.radius, screen.max.y) << i;
    EXPECT_FALSE(kControls.stick.Contains(disc.centre)) << i;
    for (std::size_t j = i + 1; j < buttons.size(); ++j) {
      EXPECT_GE(Vector2Distance(disc.centre, buttons[j].centre),
                disc.radius + buttons[j].radius)
          << i << " and " << j;
    }
  }
}

// On Android the screen is measured in pixels, 2.625 of them to a point on a
// Pixel 6, and a thumb is as big as it is elsewhere.
TEST(TouchControls, AreAsBigInTheHandWhereTheScreenIsMeasuredInPixels) {
  constexpr float kPixels = 2.625f;
  nanommo::SetPixelsPerPoint(kPixels);
  const nanommo::TouchControls pixels =
      nanommo::TouchControlsIn({.max = {852.0f * kPixels, 393.0f * kPixels}});
  // A finger 20 pixels from where it landed is under 8 points from it, and
  // still taps, and the stick runs past 42 points, which is 110 pixels.
  nanommo::Fingers fingers;
  fingers.Update(Points{{.id = 7, .at = kWorld}}, Zones(), 0.0f);
  fingers.Update(Points{{.id = 7, .at = Plus(kWorld, 20.0f, 0)}}, Zones(),
                 kFrame);
  fingers.Update({}, Zones(), kFrame);
  const bool tapped = fingers.tap().has_value();
  const bool walking = nanommo::StickRunning(kThumb, Plus(kThumb, 0, -100.0f));
  const bool running = nanommo::StickRunning(kThumb, Plus(kThumb, 0, -112.0f));
  nanommo::SetPixelsPerPoint(1.0f);

  EXPECT_FLOAT_EQ(pixels.attack.radius, kControls.attack.radius * kPixels);
  EXPECT_FLOAT_EQ(pixels.attack.centre.x, kControls.attack.centre.x * kPixels);
  EXPECT_FLOAT_EQ(pixels.skills[0].centre.y,
                  kControls.skills[0].centre.y * kPixels);
  EXPECT_FLOAT_EQ(pixels.stick_rest.radius,
                  kControls.stick_rest.radius * kPixels);
  EXPECT_TRUE(tapped);
  EXPECT_FALSE(walking);
  EXPECT_TRUE(running);
}

TEST(TouchScreen, IsAsThePageAsksAndOtherwiseAsTheScreenIs) {
  EXPECT_TRUE(nanommo::TouchFrom(true, false, false));
  EXPECT_FALSE(nanommo::TouchFrom(false, true, true));
  EXPECT_TRUE(nanommo::TouchFrom(std::nullopt, true, false));
  EXPECT_TRUE(nanommo::TouchFrom(std::nullopt, false, true));
  EXPECT_FALSE(nanommo::TouchFrom(std::nullopt, false, false));
  // A computer's is off.
  EXPECT_FALSE(nanommo::TouchScreen());
}
