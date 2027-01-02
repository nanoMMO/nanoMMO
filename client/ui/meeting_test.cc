#include "client/ui/meeting.h"

#include <vector>

#include <imgui.h>
#include "gtest/gtest.h"

#include "client/ui/theme.h"

namespace {

using nanommo::BesideBoth;

constexpr float kScreen = 1600.0f;
constexpr float kFree = 1400.0f;

class Meeting : public testing::Test {
 protected:
  void SetUp() override { ImGui::CreateContext(); }
  void TearDown() override { ImGui::DestroyContext(); }
};

TEST_F(Meeting, OpensOnTheRightWhereThereIsRoom) {
  EXPECT_GT(BesideBoth(kScreen, kFree, 800.0f, 700.0f, 400.0f), 800.0f);
  EXPECT_GT(BesideBoth(kScreen, kFree, 800.0f, 900.0f, 400.0f), 900.0f);
}

TEST_F(Meeting, OpensOnTheLeftInPlaceOfOverTheQuests) {
  EXPECT_LT(BesideBoth(kScreen, kFree, 800.0f, 1000.0f, 400.0f) + 400.0f,
            800.0f);
  EXPECT_GT(BesideBoth(kScreen, kScreen, 800.0f, 1000.0f, 400.0f), 1000.0f);
  EXPECT_GT(BesideBoth(kScreen, kFree, 300.0f, 1000.0f, 400.0f), 1000.0f);
}

TEST_F(Meeting, OpensOnTheLeftOfSomeoneAtTheRight) {
  EXPECT_LT(BesideBoth(kScreen, kFree, 800.0f, 1300.0f, 400.0f) + 400.0f,
            800.0f);
}

TEST_F(Meeting, StaysOnTheScreenWhenItsTooWide) {
  for (const float them : {200.0f, 800.0f, 1400.0f}) {
    const float at = BesideBoth(kScreen, kFree, 800.0f, them, 1100.0f);
    EXPECT_GE(at, 0.0f);
    EXPECT_LE(at + 1100.0f, kScreen);
  }
}

TEST_F(Meeting, EndsPastSixMeters) {
  std::vector<nanommo::Figure> figures(2);
  figures[0].you = true;
  figures[1].id = 9;
  figures[1].npc = true;
  figures[1].position = {5.5f, 0.0f, 0.0f};
  EXPECT_FALSE(nanommo::WalkedAway({.figures = figures}, 9));
  figures[1].position = {5.5f, 0.0f, 3.0f};
  EXPECT_TRUE(nanommo::WalkedAway({.figures = figures}, 9));
  EXPECT_FALSE(nanommo::WalkedAway({.figures = figures}, 4));
}

}  // namespace
