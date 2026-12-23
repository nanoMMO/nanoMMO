#include "client/figures/held_poses.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

#include <gtest/gtest.h>

namespace {

constexpr float kFrame = 1.0f / 60.0f;

nanommo::Figure Walker(uint32_t id) {
  return {.id = id,
          .from = nanommo::protocol::MOTION_WALK,
          .to = nanommo::protocol::MOTION_WALK};
}

class HeldPosesTest : public ::testing::Test {
 protected:
  void SetUp() override { poses_.set_rate(12.0f); }

  float Frame() {
    figure_.to_time += kFrame;
    figure_.position.x += kFrame;
    std::vector<nanommo::Figure> figures = {figure_};
    poses_.Apply(figures, kFrame);
    drawn_ = figures[0];
    return drawn_.to_time;
  }

  nanommo::HeldPoses poses_;
  nanommo::Figure figure_ = Walker(1);
  nanommo::Figure drawn_;
};

TEST_F(HeldPosesTest, ShowsTwelvePosesASecond) {
  std::set<float> times;
  for (int i = 0; i < 600; ++i) {
    times.insert(Frame());
  }
  EXPECT_NEAR(times.size(), 120, 2);
}

TEST_F(HeldPosesTest, MovesTheFigureOnEachFrame) {
  for (int i = 0; i < 20; ++i) {
    Frame();
    EXPECT_EQ(drawn_.position.x, figure_.position.x);
  }
}

TEST_F(HeldPosesTest, IsNeverMoreThanAStepBehind) {
  for (int i = 0; i < 600; ++i) {
    EXPECT_LT(figure_.to_time - Frame(), 1.0f / 12.0f + kFrame);
  }
}

TEST_F(HeldPosesTest, StartsADashAtOnce) {
  Frame();
  Frame();
  ++figure_.rush.count;
  EXPECT_EQ(Frame(), figure_.to_time);
}

TEST_F(HeldPosesTest, StartsANewMotionAtOnce) {
  Frame();
  while (Frame() != figure_.to_time) {
  }
  Frame();
  ASSERT_NE(drawn_.to_time, figure_.to_time);
  figure_.to = nanommo::protocol::MOTION_ATTACK;
  figure_.to_time = 0.0f;
  Frame();
  EXPECT_EQ(drawn_.to, nanommo::protocol::MOTION_ATTACK);
  EXPECT_EQ(drawn_.to_time, figure_.to_time);
}

TEST_F(HeldPosesTest, ShowsTheFrameOfAHit) {
  Frame();
  while (Frame() != figure_.to_time) {
  }
  poses_.Hit(9, 2);
  Frame();
  ASSERT_NE(drawn_.to_time, figure_.to_time);
  poses_.Hit(9, 1);
  Frame();
  EXPECT_EQ(drawn_.to_time, figure_.to_time);
}

TEST_F(HeldPosesTest, SpreadsACrowdOverTheFrames) {
  std::vector<nanommo::Figure> crowd;
  for (uint32_t id = 1; id <= 50; ++id) {
    crowd.push_back(Walker(id));
  }
  poses_.Apply(crowd, kFrame);
  int most = 0;
  for (int frame = 0; frame < 30; ++frame) {
    int fresh = 0;
    for (nanommo::Figure& figure : crowd) {
      figure.to_time = static_cast<float>(frame + 1);
    }
    std::vector<nanommo::Figure> drawn = crowd;
    poses_.Apply(drawn, kFrame);
    for (std::size_t i = 0; i < drawn.size(); ++i) {
      fresh += drawn[i].to_time == crowd[i].to_time ? 1 : 0;
    }
    most = std::max(most, fresh);
  }
  EXPECT_LT(most, 20);
}

TEST_F(HeldPosesTest, LeavesThePosesAloneWithoutARate) {
  poses_.set_rate(0.0f);
  for (int i = 0; i < 20; ++i) {
    EXPECT_EQ(Frame(), figure_.to_time);
  }
}

}  // namespace
