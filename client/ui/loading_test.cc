#include "client/ui/loading.h"

#include "gtest/gtest.h"

namespace {
constexpr float kFrame = 1.0f / 60.0f;

void Wait(nanommo::Loading& loading, float seconds) {
  for (float time = 0.0f; time < seconds; time += kFrame) {
    loading.Update(kFrame);
  }
}

}  // namespace

TEST(Loading, ShowsTheWorldUntilAskedToCover) {
  nanommo::Loading loading;
  EXPECT_EQ(loading.cover(), 0.0f);
  EXPECT_EQ(loading.clear(), 1.0f);
  EXPECT_FALSE(loading.covering());
}

TEST(Loading, FadesInAndIsCoveredOnlyOnceACoveredFrameIsDrawn) {
  nanommo::Loading loading;
  loading.Cover();
  EXPECT_EQ(loading.cover(), 0.0f);
  EXPECT_EQ(loading.clear(), 1.0f);

  Wait(loading, nanommo::Loading::kFade / 2.0f);
  loading.Cover();
  EXPECT_NEAR(loading.cover(), 0.5f, 0.1f);
  EXPECT_FALSE(loading.covered());

  while (loading.cover() < 1.0f) {
    EXPECT_FALSE(loading.covered());
    loading.Update(kFrame);
  }
  EXPECT_FALSE(loading.covered());
  loading.Update(kFrame);
  EXPECT_TRUE(loading.covered());
  EXPECT_EQ(loading.clear(), 0.0f);
}

TEST(Loading, StaysUpLongEnoughToReadHoweverSoonTheLandIsBuilt) {
  nanommo::Loading loading;
  loading.Cover();
  loading.Update(kFrame);
  loading.Lift();
  EXPECT_TRUE(loading.covering());
  Wait(loading, nanommo::Loading::kShortest / 2.0f);
  EXPECT_TRUE(loading.covering());
  Wait(loading, nanommo::Loading::kShortest / 2.0f + kFrame);
  EXPECT_FALSE(loading.covering());
  EXPECT_GT(loading.cover(), 0.0f);
  Wait(loading, nanommo::Loading::kLift);
  loading.Cover();
  loading.Update(kFrame);
  Wait(loading, nanommo::Loading::kShortest);
  loading.Lift();
  EXPECT_FALSE(loading.covering());
}

TEST(Loading, CountsTheTimeThatALandTakesToBuild) {
  nanommo::Loading loading;
  loading.CoverAtOnce();
  loading.Update(kFrame);
  ASSERT_TRUE(loading.covered());
  loading.Update(nanommo::Loading::kShortest);
  loading.Lift();
  EXPECT_FALSE(loading.covering());
  EXPECT_EQ(loading.cover(), 1.0f);
}

TEST(Loading, FadesInAtItsPaceThroughALongFrame) {
  nanommo::Loading loading;
  loading.Cover();
  loading.Update(nanommo::Loading::kShortest);
  EXPECT_LT(loading.cover(), 0.5f);
  Wait(loading, nanommo::Loading::kFade + 3.0f * kFrame);
  ASSERT_TRUE(loading.covered());
  loading.Lift();
  EXPECT_TRUE(loading.covering());
}

TEST(Loading, CoversTheFirstFrameOfTheClient) {
  nanommo::Loading loading;
  loading.CoverAtOnce();
  EXPECT_EQ(loading.cover(), 1.0f);
  EXPECT_EQ(loading.clear(), 0.0f);
  EXPECT_FALSE(loading.covered());
  loading.Update(kFrame);
  EXPECT_TRUE(loading.covered());
}

TEST(Loading, SaysOnceThatItLiftsWhileItIsStillOpaque) {
  for (const float asked : {kFrame, 2.0f * nanommo::Loading::kShortest}) {
    nanommo::Loading loading;
    loading.CoverAtOnce();
    int opaque = 0;
    int times = 0;
    for (float time = 0.0f; time < 4.0f * nanommo::Loading::kShortest;
         time += kFrame) {
      if (time >= asked && loading.covering()) {
        loading.Lift();
      }
      if (loading.lifts()) {
        ++times;
        opaque += loading.cover() == 1.0f ? 1 : 0;
      }
      loading.Update(kFrame);
    }
    EXPECT_EQ(times, 1);
    EXPECT_EQ(opaque, 1);
  }
}

TEST(Loading, FadesThenLiftsTheFogNearestFirst) {
  nanommo::Loading loading;
  loading.Cover();
  loading.Update(kFrame);
  Wait(loading, nanommo::Loading::kShortest);
  loading.Lift();
  EXPECT_FALSE(loading.covering());

  loading.Update(2.0f);
  EXPECT_GT(loading.cover(), 0.5f);
  EXPECT_LT(loading.clear(), 0.2f);

  Wait(loading, nanommo::Loading::kFade);
  EXPECT_EQ(loading.cover(), 0.0f);
  EXPECT_GT(loading.clear(), 0.5f);
  EXPECT_LT(loading.clear(), 1.0f);

  Wait(loading, nanommo::Loading::kLift);
  EXPECT_EQ(loading.clear(), 1.0f);
}

TEST(Loading, CoversAgainForTheNextLandWhileTheFogLifts) {
  nanommo::Loading loading;
  loading.Cover();
  loading.Update(kFrame);
  Wait(loading, nanommo::Loading::kShortest);
  loading.Lift();
  Wait(loading, 0.5f);

  const float clear = loading.clear();
  loading.Cover();
  EXPECT_FALSE(loading.covered());
  EXPECT_EQ(loading.clear(), clear);
  Wait(loading, nanommo::Loading::kFade + 3.0f * kFrame);
  EXPECT_TRUE(loading.covered());
}
