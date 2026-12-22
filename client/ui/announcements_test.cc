#include "client/ui/announcements.h"

#include <memory>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/window.h"
#include "client/render/offscreen.h"
#include "client/ui/gui.h"

namespace {

using nanommo::Announcements;
using Tone = nanommo::Announcements::Tone;

constexpr double kAlone =
    Announcements::kComes + Announcements::kHold + Announcements::kGoes;
constexpr double kBusy =
    Announcements::kComes + Announcements::kHoldBusy + Announcements::kGoes;

// As the client does each frame, since each step starts from the one before.
void RunTo(Announcements& announcements, double& now, double then) {
  for (; now < then; now += 0.01) {
    announcements.Update(now);
  }
}

TEST(Announcements, OneShowsForItsTimeAndIsGone) {
  Announcements announcements;
  double now = 10.0;
  EXPECT_EQ(announcements.showing(), "");

  announcements.Announce("Kindlewick", "The Meadows", Tone::kPlace);
  RunTo(announcements, now, 10.0 + kAlone - 0.1);
  EXPECT_EQ(announcements.showing(), "Kindlewick");

  RunTo(announcements, now, 10.0 + kAlone + 0.1);
  EXPECT_EQ(announcements.showing(), "");
}

TEST(Announcements, OneThatWaitsComesOnceTheFirstHasGoneWhichItHurries) {
  Announcements announcements;
  double now = 0.0;
  announcements.Announce("Ash and Bone", "Quest complete", Tone::kReached);
  announcements.Announce("Level 24", "Corvin", Tone::kReached);

  RunTo(announcements, now, kBusy - 0.1);
  EXPECT_EQ(announcements.showing(), "Ash and Bone");

  RunTo(announcements, now, kBusy + 0.1);
  EXPECT_EQ(announcements.showing(), "Level 24");

  RunTo(announcements, now, kBusy + kAlone - 0.1);
  EXPECT_EQ(announcements.showing(), "Level 24");
}

TEST(Announcements, OneThatIsThereAlreadyIsntAddedAgain) {
  Announcements announcements;
  double now = 0.0;
  announcements.Announce("Level 24", "Corvin", Tone::kReached);
  announcements.Announce("Level 24", "Corvin", Tone::kReached);

  RunTo(announcements, now, kAlone + 0.1);

  EXPECT_EQ(announcements.showing(), "");
}

TEST(Announcements, ClearingThemLeavesNoneToShow) {
  Announcements announcements;
  double now = 0.0;
  announcements.Announce("Kindlewick", "", Tone::kPlace);
  announcements.Announce("Level 24", "Corvin", Tone::kReached);
  RunTo(announcements, now, 1.0);

  announcements.Clear();
  RunTo(announcements, now, 2.0);

  EXPECT_EQ(announcements.showing(), "");
}

TEST(Announcements, TheyAreDrawnAtTheCornerAndLeaveTheMiddleAlone) {
  const absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
      nanommo::Window::Create("test", 640, 400,
                              nanommo::Window::Visibility::kHidden);
  ASSERT_TRUE(window.ok());
  nanommo::Gui gui;
  Announcements announcements;
  const auto changed = [&](Rectangle where, bool shown) {
    const RenderTexture2D frame =
        LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
    gui.Begin(1.0f);
    if (shown) {
      announcements.Draw({0.0f, 0.0f}, false);
    }
    BeginTextureMode(frame);
    ClearBackground(BLACK);
    gui.End(true);
    EndTextureMode();
    Image image = LoadImageFromTexture(frame.texture);
    ImageFlipVertical(&image);
    int lit = 0;
    for (int y = 0; y < static_cast<int>(where.height); ++y) {
      for (int x = 0; x < static_cast<int>(where.width); ++x) {
        const Color color = GetImageColor(image, static_cast<int>(where.x) + x,
                                          static_cast<int>(where.y) + y);
        lit += color.r > 40 ? 1 : 0;
      }
    }
    UnloadImage(image);
    UnloadRenderTexture(frame);
    return static_cast<float>(lit) / (where.width * where.height);
  };
  const Rectangle corner{0.0f, 0.0f, 160.0f, 80.0f};
  const Rectangle middle{560.0f, 200.0f, 60.0f, 60.0f};
  double now = 0.0;
  announcements.Announce("Kindlewick", "The Meadows", Tone::kPlace);
  RunTo(announcements, now, 2.0);

  changed(corner, true);
  EXPECT_EQ(changed(corner, false), 0.0f);
  EXPECT_GT(changed(corner, true), 0.6f);
  EXPECT_EQ(changed(middle, true), 0.0f);
}

nanommo::protocol::Quests Done(const std::vector<uint32_t>& ids) {
  nanommo::protocol::Quests quests;
  quests.set_revision(1);
  for (const uint32_t id : ids) {
    quests.add_done(id);
  }
  return quests;
}

TEST(Milestones, AHigherLevelIsNewsOnce) {
  nanommo::Milestones milestones;
  EXPECT_EQ(milestones.Update(7, 4, Done({})).level, 0);
  EXPECT_EQ(milestones.Update(7, 5, Done({})).level, 5);
  EXPECT_EQ(milestones.Update(7, 5, Done({})).level, 0);
}

TEST(Milestones, AnotherCharacterStartsFromWhatTheyHave) {
  nanommo::Milestones milestones;
  milestones.Update(7, 4, Done({1}));

  const nanommo::Milestones::News news = milestones.Update(8, 20, Done({1, 2}));

  EXPECT_EQ(news.level, 0);
  EXPECT_TRUE(news.quests.empty());
  EXPECT_EQ(milestones.Update(8, 21, Done({1, 2})).level, 21);
}

TEST(Milestones, AQuestIsNewsOnceItsDone) {
  nanommo::Milestones milestones;
  milestones.Update(7, 4, Done({3}));

  EXPECT_EQ(milestones.Update(7, 4, Done({3, 5})).quests,
            std::vector<uint32_t>{5});
  EXPECT_TRUE(milestones.Update(7, 4, Done({3, 5})).quests.empty());
}

TEST(Milestones, QuestsThatComeAfterTheCharacterArentNews) {
  nanommo::Milestones milestones;
  EXPECT_TRUE(milestones.Update(7, 4, {}).quests.empty());
  EXPECT_TRUE(milestones.Update(7, 4, Done({3, 5})).quests.empty());
  EXPECT_EQ(milestones.Update(7, 4, Done({3, 5, 6})).quests,
            std::vector<uint32_t>{6});
}

TEST(TownGate, ComingInIsToldAndCrossingTheGateAgainIsnt) {
  nanommo::TownGate gate;
  EXPECT_FALSE(gate.Entered(false, 0.0));
  EXPECT_TRUE(gate.Entered(true, 1.0));
  EXPECT_FALSE(gate.Entered(true, 60.0));
  EXPECT_FALSE(gate.Entered(false, 61.0));
  EXPECT_FALSE(gate.Entered(true, 65.0));
}

TEST(TownGate, ComingBackFromAfarIsToldAgain) {
  nanommo::TownGate gate;
  EXPECT_TRUE(gate.Entered(true, 1.0));
  EXPECT_FALSE(gate.Entered(false, 2.0));
  EXPECT_TRUE(gate.Entered(true, 2.0 + nanommo::TownGate::kAway));
}

TEST(TownGate, OneWhoArrivesInItIsntToldTwice) {
  nanommo::TownGate gate;
  gate.Arrive(true);
  EXPECT_FALSE(gate.Entered(true, 1.1));

  gate.Arrive(false);
  EXPECT_TRUE(gate.Entered(true, 6.0));
}

}  // namespace
