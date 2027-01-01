#include "client/ui/announcements.h"

#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "client/platform/touch.h"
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

class DrawnAnnouncements : public testing::Test {
 protected:
  void SetUp() override {
    absl::StatusOr<std::unique_ptr<nanommo::Window>> window =
        nanommo::Window::Create("test", 640, 400,
                                nanommo::Window::Visibility::kHidden);
    ASSERT_TRUE(window.ok());
    window_ = *std::move(window);
    gui_.emplace();
    announcements_.emplace();
  }

  void TearDown() override {
    announcements_.reset();
    gui_.reset();
  }

  float Share(Rectangle where, const nanommo::Box& place, Color background,
              const std::function<bool(Color)>& counts) {
    const RenderTexture2D frame =
        LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
    gui_->Begin({}, 1.0f);
    announcements_->Draw(place);
    BeginTextureMode(frame);
    ClearBackground(background);
    gui_->End(true);
    EndTextureMode();
    Image image = LoadImageFromTexture(frame.texture);
    ImageFlipVertical(&image);
    int counted = 0;
    for (int y = 0; y < static_cast<int>(where.height); ++y) {
      for (int x = 0; x < static_cast<int>(where.width); ++x) {
        counted += counts(GetImageColor(image, static_cast<int>(where.x) + x,
                                        static_cast<int>(where.y) + y))
                       ? 1
                       : 0;
      }
    }
    UnloadImage(image);
    UnloadRenderTexture(frame);
    return static_cast<float>(counted) / (where.width * where.height);
  }

  std::unique_ptr<nanommo::Window> window_;
  std::optional<nanommo::Gui> gui_;
  std::optional<Announcements> announcements_;
};

TEST_F(DrawnAnnouncements, AreAtTheCornerAndLeaveTheMiddleAlone) {
  const nanommo::Box place{{0.0f, 0.0f}, {400.0f, 250.0f}};
  const auto dark = [](Color color) { return color.r < 200; };
  const Rectangle corner{0.0f, 0.0f, 160.0f, 80.0f};
  const Rectangle middle{560.0f, 200.0f, 60.0f, 60.0f};
  Share(corner, place, WHITE, dark);
  EXPECT_EQ(Share(corner, place, WHITE, dark), 0.0f);

  double now = 0.0;
  announcements_->Announce("Kindlewick", "The Meadows", Tone::kPlace);
  RunTo(*announcements_, now, 2.0);
  EXPECT_GT(Share(corner, place, WHITE, dark), 0.6f);
  EXPECT_EQ(Share(middle, place, WHITE, dark), 0.0f);
}

TEST_F(DrawnAnnouncements, LongWordsKeepInsideTheirPlace) {
  const auto bright = [](Color color) { return color.r > 170; };
  double now = 0.0;
  announcements_->Announce("Graphics turned down",
                           "Medium quality, 80% resolution, 60 frames",
                           Tone::kReached);
  RunTo(*announcements_, now, 2.0);
  for (const float width : {400.0f, 300.0f, 200.0f}) {
    const nanommo::Box place{{0.0f, 0.0f}, {width, 250.0f}};
    const Rectangle inside{0.0f, 0.0f, width, 250.0f};
    const Rectangle beside{width, 0.0f, 640.0f - width, 400.0f};
    Share(inside, place, BLACK, bright);
    EXPECT_GT(Share(inside, place, BLACK, bright), 0.01f) << width;
    EXPECT_EQ(Share(beside, place, BLACK, bright), 0.0f) << width;
  }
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

TEST(WarNews, AWarIsNewsOnceUntilTheNextOne) {
  nanommo::WarNews news;
  nanommo::protocol::GuildWar war;
  EXPECT_FALSE(news.Started(war));
  war.set_enemy("Lake Company");
  EXPECT_TRUE(news.Started(war));
  war.set_enemy_kills(1);
  EXPECT_FALSE(news.Started(war));
  war.Clear();
  EXPECT_FALSE(news.Started(war));
  war.set_enemy("Lake Company");
  EXPECT_TRUE(news.Started(war));
}

TEST(WarNews, TheResultOfAWarIsNewsToThoseWhoSawItEnd) {
  nanommo::WarNews news;
  nanommo::protocol::Guild guild;
  EXPECT_FALSE(news.Decided(guild));
  guild.set_name("Iron Wolves");
  guild.mutable_last_war()->set_ended(1000);
  EXPECT_FALSE(news.Decided(guild));
  guild.mutable_last_war()->set_ended(2800);
  EXPECT_TRUE(news.Decided(guild));
  EXPECT_FALSE(news.Decided(guild));
  guild.clear_last_war();
  EXPECT_FALSE(news.Decided(guild));
  guild.mutable_last_war()->set_ended(2800);
  EXPECT_FALSE(news.Decided(guild));

  guild.set_name("Stone Bears");
  guild.mutable_last_war()->set_ended(5000);
  EXPECT_FALSE(news.Decided(guild));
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
