#include "client/scenery/eruption.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

#include "client/scenery/basalt.h"

namespace {

constexpr float kFrame = 1.0f / 60.0f;

const nanommo::Volcano kVolcano{.z = -150.0f, .radius = 104.0f};

TEST(Eruption, LandsItsBombsWhereItsTold) {
  nanommo::Eruption eruption(kVolcano, 10, 3);
  const std::vector<Vector3> places = {{20.0f, 0.0f, 10.0f},
                                       {-30.0f, 0.0f, -40.0f}};
  int landed = 0;
  for (int frame = 0; frame < 3000; ++frame) {
    eruption.Update(kFrame, places);
    for (const nanommo::Eruption::Splash& splash : eruption.splashes()) {
      const bool there = std::ranges::any_of(places, [&](Vector3 place) {
        return std::hypot(splash.at.x - place.x, splash.at.y - place.y,
                          splash.at.z - place.z) < 0.05f;
      });
      EXPECT_TRUE(there) << splash.at.x << ", " << splash.at.z;
      landed += splash.since < 1.5f * kFrame ? 1 : 0;
    }
  }
  EXPECT_GT(landed, 5);
}

TEST(Eruption, ThrowsNoBombsWithoutAPlaceForThem) {
  nanommo::Eruption eruption(kVolcano, 10, 3);
  for (int frame = 0; frame < 1200; ++frame) {
    eruption.Update(kFrame, {});
    ASSERT_TRUE(eruption.bombs().empty());
  }
}

TEST(Eruption, ThrowsHigherInASurgeAndDiesDownAfterIt) {
  nanommo::Eruption eruption(kVolcano, 200, 3);
  const auto fastest = [&] {
    const auto& sparks = eruption.sparks();
    return std::ranges::max(sparks, {}, [](const auto& s) { return s.speed.y; })
        .speed.y;
  };
  for (int frame = 0; frame < 600; ++frame) {
    eruption.Update(kFrame, {});
  }
  EXPECT_LT(eruption.strength(), 0.01f);
  const float before = fastest();
  eruption.Surge(1.0f);
  float strongest = 0.0f;
  float highest = 0.0f;
  for (int frame = 0; frame < 240; ++frame) {
    eruption.Update(kFrame, {});
    strongest = std::max(strongest, eruption.strength());
    highest = std::max(highest, fastest());
  }
  EXPECT_GT(strongest, 0.9f);
  EXPECT_GT(highest, 1.3f * before);
  for (int frame = 0; frame < 900; ++frame) {
    eruption.Update(kFrame, {});
  }
  EXPECT_LT(eruption.strength(), 0.01f);
}

TEST(Eruption, FlashesAsLightningStrikesAndFades) {
  nanommo::Eruption eruption(kVolcano, 10, 3);
  int strikes = 0;
  bool dark = false;
  for (int frame = 0; frame < 1800; ++frame) {
    eruption.Update(kFrame, {});
    const bool struck = !eruption.TakeStruck().empty();
    strikes += struck ? 1 : 0;
    if (struck) {
      EXPECT_GT(eruption.flash(), 0.7f);
    }
    dark = dark || eruption.flash() == 0.0f;
    EXPECT_LE(eruption.flash(), 1.0f);
  }
  EXPECT_GE(strikes, 2);
  EXPECT_LE(strikes, 8);
  EXPECT_TRUE(dark);
}

}  // namespace
