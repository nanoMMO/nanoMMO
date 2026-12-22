#include "client/scenery/tread.h"

#include <cmath>
#include <vector>

#include <raylib.h>
#include "gtest/gtest.h"

namespace {
constexpr float kFrame = 1.0f / 60.0f;

void Pass(nanommo::Tread& tread, float seconds, Vector2 middle,
          const std::vector<nanommo::Foot>& feet) {
  for (float t = 0.0f; t < seconds; t += kFrame) {
    tread.Update(kFrame, middle, feet);
  }
}

float Push(const nanommo::Tread::Bent& bent) {
  return std::hypot(bent.x, bent.z);
}

}  // namespace

TEST(Tread, PushesTheGrassAwayFromAFoot) {
  nanommo::Tread tread;
  Pass(tread, 0.3f, {0.0f, 0.0f}, {{.at = {2.0f, 1.0f}, .radius = 0.5f}});
  const nanommo::Tread::Bent east = tread.At(2.4f, 1.0f);
  EXPECT_GT(east.x, 0.7f);
  EXPECT_GT(east.down, 0.8f);
  EXPECT_LT(tread.At(1.6f, 1.0f).x, -0.7f);
  EXPECT_GT(tread.At(2.0f, 1.4f).z, 0.7f);
  EXPECT_EQ(Push(tread.At(4.0f, 1.0f)), 0.0f);
}

TEST(Tread, LetsTheGrassRiseAgain) {
  nanommo::Tread tread;
  Pass(tread, 0.3f, {0.0f, 0.0f}, {{.at = {2.0f, 1.0f}, .radius = 0.5f}});
  const nanommo::Tread::Bent pressed = tread.At(2.4f, 1.0f);
  Pass(tread, 0.1f, {0.0f, 0.0f}, {});
  EXPECT_GT(Push(tread.At(2.4f, 1.0f)), 0.5f * Push(pressed));
  Pass(tread, 1.4f, {0.0f, 0.0f}, {});
  EXPECT_LT(Push(tread.At(2.4f, 1.0f)), 0.2f);
  EXPECT_LT(tread.At(2.4f, 1.0f).down, 0.2f);
  Pass(tread, 5.0f, {0.0f, 0.0f}, {});
  EXPECT_EQ(Push(tread.At(2.4f, 1.0f)), 0.0f);
  tread.Update(kFrame, {0.0f, 0.0f}, {});
  EXPECT_FALSE(tread.changed());
}

TEST(Tread, KeepsWhatIsStillNearAsTheMiddleMoves) {
  nanommo::Tread tread;
  const std::vector<nanommo::Foot> foot = {{.at = {10.0f, 0.0f}}};
  Pass(tread, 0.3f, {0.0f, 0.0f}, foot);
  const float before = Push(tread.At(10.3f, 0.0f));
  tread.Update(kFrame, {8.0f, 3.0f}, foot);
  EXPECT_NEAR(Push(tread.At(10.3f, 0.0f)), before, 0.05f);
  tread.Update(kFrame, {-20.0f, 0.0f}, {});
  EXPECT_EQ(Push(tread.At(10.3f, 0.0f)), 0.0f);
  EXPECT_EQ(Push(tread.At(10.3f - 32.0f, 0.0f)), 0.0f);
}

TEST(Tread, PressesARingAndLeavesItsMiddle) {
  nanommo::Tread tread;
  Pass(tread, 0.3f, {0.0f, 0.0f},
       {{.at = {0.0f, 0.0f}, .radius = 6.0f, .inner = 5.0f}});
  EXPECT_GT(tread.At(5.5f, 0.0f).down, 0.8f);
  EXPECT_EQ(tread.At(2.0f, 0.0f).down, 0.0f);
  EXPECT_EQ(tread.At(8.0f, 0.0f).down, 0.0f);
}
