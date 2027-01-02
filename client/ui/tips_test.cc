#include "client/ui/tips.h"

#include <array>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "gtest/gtest.h"

namespace {
constexpr std::array<nanommo::Tip, 3> kThree = {
    {{"Run."}, {"Press W.", true}, {"Hide."}}};

}  // namespace

TEST(Tips, ShowsAnotherOneEachTimeTheScreenComesUp) {
  nanommo::Tips tips{kThree};
  EXPECT_EQ(tips.text(), nullptr);
  std::set<std::string> seen;
  for (int i = 0; i < 3; ++i) {
    tips.Follow(true, false);
    const std::string shown = tips.text();
    tips.Follow(true, false);
    EXPECT_EQ(tips.text(), shown);
    tips.Follow(false, false);
    EXPECT_EQ(tips.text(), shown);
    seen.insert(shown);
  }
  EXPECT_EQ(seen.size(), 3u);
}

TEST(Tips, ShowsTheFittingOneEverySecondTime) {
  constexpr nanommo::Tip kFitting = {"Drink."};
  constexpr nanommo::Tip kKey = {"Press B.", true};
  nanommo::Tips tips{kThree};
  std::vector<std::string> seen;
  for (int i = 0; i < 3; ++i) {
    tips.Follow(true, false, &kFitting);
    seen.emplace_back(tips.text());
    tips.Follow(false, false);
  }
  EXPECT_EQ(seen[0], "Drink.");
  EXPECT_NE(seen[1], "Drink.");
  EXPECT_EQ(seen[2], "Drink.");

  tips.Follow(true, true, &kKey);
  EXPECT_STRNE(tips.text(), "Press B.");
}

TEST(Tips, LeavesOutTheKeysOnATouchScreen) {
  nanommo::Tips tips{kThree};
  std::set<std::string> seen;
  for (int i = 0; i < 6; ++i) {
    tips.Follow(true, true);
    seen.insert(tips.text());
    tips.Follow(false, true);
  }
  EXPECT_EQ(seen, (std::set<std::string>{"Run.", "Hide."}));
}

TEST(Tips, EachScreenHasSomeForATouchScreenToo) {
  for (const std::span<const nanommo::Tip> tips :
       {nanommo::LoadingTips(), nanommo::DeathTips()}) {
    int without_keys = 0;
    for (const nanommo::Tip& tip : tips) {
      without_keys += tip.keys ? 0 : 1;
    }
    EXPECT_GE(without_keys, 3);
  }
}
