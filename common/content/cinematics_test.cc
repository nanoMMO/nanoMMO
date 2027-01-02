#include "common/content/cinematics.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>

#include <gtest/gtest.h>
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"

#include "common/content/content.h"
#include "common/content/film.h"

namespace nanommo {
namespace {

bool Has(const std::string& text, const std::string& part) {
  return text.contains(part);
}

constexpr char kOrbit[] = "orbit { radius: 5 up: 2 to: 90 }";

std::string Playing(const std::string& starts, const std::string& shots) {
  return absl::StrCat("cinematics { id: 1 name: \"Dawn\" land: \"Meadows\" ",
                      starts, " ", shots, " }");
}

cinematics::Cinematic Parsed(const std::string& starts,
                             const std::string& shots) {
  const absl::StatusOr<CinematicTable> table =
      ParseCinematics(Playing(starts, shots));
  EXPECT_TRUE(table.ok()) << table.status();
  return table.ok() ? table->at(1) : cinematics::Cinematic();
}

std::string ErrorOf(const std::string& starts, const std::string& shots) {
  return std::string(
      ParseCinematics(Playing(starts, shots)).status().message());
}

TEST(CinematicsTest, GivesTheLinesTheirTimes) {
  const cinematics::Cinematic dawn =
      Parsed("new_character: true",
             absl::StrCat("shots { ", kOrbit,
                          " fade_in: 1 lines { text: \"Fourteen chars\" } "
                          "lines { text: \"And one more..\" } }"));
  const cinema::Shot& shot = dawn.shots(0);
  EXPECT_EQ(shot.land(), "Meadows");
  EXPECT_FLOAT_EQ(shot.lines(0).at(), 1.4f);
  EXPECT_FLOAT_EQ(shot.lines(0).lasts(), 2.2f);
  EXPECT_FLOAT_EQ(shot.lines(1).at(), 4.0f);
  EXPECT_FLOAT_EQ(shot.seconds(), 6.8f);
  EXPECT_FLOAT_EQ(LengthOf(dawn), 6.8f);
}

TEST(CinematicsTest, KeepsTheTimesOfTheFile) {
  const cinematics::Cinematic dawn = Parsed(
      "done: 3",
      absl::StrCat("shots { ", kOrbit,
                   " seconds: 9 lines { at: 2 lasts: 3 text: \"Then\" } }"));
  EXPECT_FLOAT_EQ(dawn.shots(0).lines(0).at(), 2.0f);
  EXPECT_FLOAT_EQ(dawn.shots(0).lines(0).lasts(), 3.0f);
  EXPECT_FLOAT_EQ(dawn.shots(0).seconds(), 9.0f);
}

TEST(CinematicsTest, RefusesWhatCannotPlay) {
  const std::string shot = absl::StrCat("shots { ", kOrbit, " seconds: 5 }");
  EXPECT_PRED2(Has, ErrorOf("", shot), "nothing starts it");
  EXPECT_PRED2(Has, ErrorOf("done: 1", ""), "no land or no shots");
  EXPECT_PRED2(Has, ErrorOf("done: 1", "shots { seconds: 5 }"),
               "shot 1 has no camera");
  EXPECT_PRED2(Has, ErrorOf("done: 1", absl::StrCat("shots { ", kOrbit, " }")),
               "neither seconds nor lines");
  EXPECT_PRED2(
      Has,
      ErrorOf("done: 1", absl::StrCat("shots { ", kOrbit, " seconds: 121 }")),
      "120 s are the most");
  EXPECT_PRED2(Has,
               ErrorOf("done: 1", "shots { portrait { npc: 1 } seconds: 5 }"),
               "a portrait of nobody");
}

TEST(CinematicsTest, RefusesLinesThatOverlap) {
  EXPECT_PRED2(Has,
               ErrorOf("done: 1", absl::StrCat("shots { ", kOrbit,
                                               " lines { lasts: 4 text: \"A\" }"
                                               " lines { at: 3 text: \"B\" }"
                                               " }")),
               "a line at 3 s");
  EXPECT_PRED2(Has,
               ErrorOf("done: 1", absl::StrCat("shots { ", kOrbit,
                                               " seconds: 2"
                                               " lines { lasts: 4 text: \"A\" }"
                                               " }")),
               "before the last line");
}

class StartsForTest : public ::testing::Test {
 protected:
  StartsForTest() {
    quests::Quest quest;
    quest.set_id(3);
    quest.mutable_kill()->set_count(2);
    quests_.emplace(3, quest);
  }

  bool Starts(const std::string& starts) const {
    const std::string shot = absl::StrCat("shots { ", kOrbit, " seconds: 5 }");
    return StartsFor(Parsed(starts, shot), quests_, progress_);
  }

  std::map<uint32_t, quests::Quest> quests_;
  QuestProgress progress_;
};

TEST_F(StartsForTest, ANewCharacterIsOfLevelOneWithoutQuestsDone) {
  EXPECT_TRUE(Starts("new_character: true"));
  progress_.level = 2;
  EXPECT_FALSE(Starts("new_character: true"));
  progress_.level = 1;
  progress_.done.insert(1);
  EXPECT_FALSE(Starts("new_character: true"));
}

TEST_F(StartsForTest, AQuestStartsItFromTakingToTurningIn) {
  EXPECT_FALSE(Starts("taken: 3"));
  progress_.on[3] = 0;
  EXPECT_TRUE(Starts("taken: 3"));
  EXPECT_FALSE(Starts("reached: 3"));
  progress_.on[3] = 2;
  EXPECT_TRUE(Starts("reached: 3"));
  EXPECT_FALSE(Starts("done: 3"));
  progress_.on.clear();
  progress_.done.insert(3);
  EXPECT_TRUE(Starts("done: 3"));
  EXPECT_FALSE(Starts("reached: 3"));
}

TEST_F(StartsForTest, OnceForEachCharacter) {
  progress_.done.insert(3);
  progress_.flags.insert(WatchedFlag(1));
  EXPECT_FALSE(Starts("done: 3"));
}

class CheckedCinematicsTest : public ::testing::Test {
 protected:
  CheckedCinematicsTest() : content_(*ReadContent(NANOMMO_CONTENT)) {
    content_.cinematics = {
        {1, Parsed("new_character: true",
                   absl::StrCat("shots { ", kOrbit, " seconds: 5 }"))}};
  }

  std::string Error() const {
    return std::string(CheckContent(content_).message());
  }

  Content content_;
};

TEST_F(CheckedCinematicsTest, NameWhatIsInTheContent) {
  EXPECT_EQ(Error(), "");
  cinematics::Cinematic& dawn = content_.cinematics.at(1);
  cinema::Shot& shot = *dawn.mutable_shots(0);
  shot.add_npcs()->set_kind(999);
  EXPECT_PRED2(Has, Error(), "there's no NPC 999");
  shot.clear_npcs();
  shot.add_lines()->set_npc(998);
  EXPECT_PRED2(Has, Error(), "there's no NPC 998");
  shot.clear_lines();
  dawn.set_done(997);
  EXPECT_PRED2(Has, Error(), "a quest 997 that doesn't exist");
}

TEST_F(CheckedCinematicsTest, StartInTheLandOfTheirQuest) {
  const auto quest = std::ranges::find_if(content_.quests, [](const auto& q) {
    return q.second.land() == "Meadows";
  });
  ASSERT_NE(quest, content_.quests.end());
  cinematics::Cinematic& dawn = content_.cinematics.at(1);
  dawn.set_taken(quest->first);
  EXPECT_EQ(Error(), "");
  dawn.set_land("Crypt");
  EXPECT_PRED2(Has, Error(), "while the cinematic is in Crypt");
}

TEST_F(CheckedCinematicsTest, TheHashLeavesOutWhatTheClientAloneReads) {
  const uint64_t hash = ClientHash(content_);
  cinematics::Cinematic& dawn = content_.cinematics.at(1);
  dawn.mutable_shots(0)->set_seconds(7.0f);
  dawn.set_song("night-train");
  EXPECT_EQ(ClientHash(content_), hash);
  dawn.set_done(1);
  EXPECT_NE(ClientHash(content_), hash);
}

}  // namespace
}  // namespace nanommo
